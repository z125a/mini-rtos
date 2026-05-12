#include "rtos_event_group.h"
#include "rtos_scheduler.h"
#include "rtos_port.h"

rtos_err_t rtos_event_group_create(rtos_event_group_t *eg)
{
    if (!eg) return RTOS_ERR_INVALID_PARAM;

    eg->bits = 0;
    rtos_list_init(&eg->wait_list);
    return RTOS_OK;
}

uint32_t rtos_event_group_set(rtos_event_group_t *eg, uint32_t bits_to_set)
{
    if (!eg) return 0;

    rtos_port_enter_critical();

    eg->bits |= bits_to_set;
    uint32_t result = eg->bits;

    /* Check waiting tasks */
    bool need_reschedule = false;
    rtos_list_node_t *node = eg->wait_list.head.next;

    while (node != &eg->wait_list.head) {
        rtos_list_node_t *next = node->next;
        rtos_tcb_t *tcb = RTOS_CONTAINER_OF(node, rtos_tcb_t, state_node);

        bool matched = false;
        if (tcb->event_wait_all) {
            matched = (eg->bits & tcb->event_wait_bits) == tcb->event_wait_bits;
        } else {
            matched = (eg->bits & tcb->event_wait_bits) != 0;
        }

        if (matched) {
            if (tcb->event_auto_clear) {
                eg->bits &= ~tcb->event_wait_bits;
            }
            rtos_list_remove(&eg->wait_list, node);
            tcb->block_result = RTOS_OK;
            tcb->state = TASK_STATE_READY;
            tcb->time_slice = RTOS_TIME_SLICE_TICKS;
            rtos_scheduler_ready(tcb);
            need_reschedule = true;
        }

        node = next;
    }

    rtos_port_exit_critical();

    if (need_reschedule) {
        rtos_scheduler_reschedule();
    }

    return result;
}

uint32_t rtos_event_group_clear(rtos_event_group_t *eg, uint32_t bits_to_clear)
{
    if (!eg) return 0;

    rtos_port_enter_critical();
    uint32_t prev = eg->bits;
    eg->bits &= ~bits_to_clear;
    rtos_port_exit_critical();

    return prev;
}

uint32_t rtos_event_group_wait(rtos_event_group_t *eg, uint32_t bits_to_wait,
                                bool wait_all, bool auto_clear,
                                rtos_tick_t timeout)
{
    if (!eg || bits_to_wait == 0) return 0;

    rtos_port_enter_critical();

    /* Check if already satisfied */
    bool matched = false;
    if (wait_all) {
        matched = (eg->bits & bits_to_wait) == bits_to_wait;
    } else {
        matched = (eg->bits & bits_to_wait) != 0;
    }

    if (matched) {
        uint32_t result = eg->bits;
        if (auto_clear) {
            eg->bits &= ~bits_to_wait;
        }
        rtos_port_exit_critical();
        return result;
    }

    if (timeout == RTOS_NO_WAIT) {
        rtos_port_exit_critical();
        return eg->bits;
    }

    /* Block */
    rtos_tcb_t *tcb = rtos_scheduler_get_current();
    if (!tcb) {
        rtos_port_exit_critical();
        return 0;
    }

    rtos_scheduler_unready(tcb);
    tcb->state = TASK_STATE_BLOCKED;
    tcb->block_obj = eg;
    tcb->event_wait_bits = bits_to_wait;
    tcb->event_wait_all = wait_all;
    tcb->event_auto_clear = auto_clear;
    tcb->block_result = RTOS_OK;
    rtos_list_insert_tail(&eg->wait_list, &tcb->state_node);

    if (timeout != RTOS_WAIT_FOREVER) {
        rtos_scheduler_delay_task(tcb, timeout);
    }

    rtos_port_exit_critical();
    rtos_scheduler_reschedule();

    /* Resumed */
    rtos_port_enter_critical();
    uint32_t result = eg->bits;

    if (tcb->block_result == RTOS_ERR_TIMEOUT) {
        if (tcb->state_node.next) {
            rtos_list_remove(&eg->wait_list, &tcb->state_node);
        }
    }

    tcb->block_obj = NULL;
    rtos_port_exit_critical();

    return result;
}

uint32_t rtos_event_group_get(rtos_event_group_t *eg)
{
    if (!eg) return 0;
    return eg->bits;
}
