#include "rtos_semaphore.h"
#include "rtos_scheduler.h"
#include "rtos_port.h"

rtos_err_t rtos_semaphore_create(rtos_semaphore_t *sem, uint32_t max_count,
                                  uint32_t initial_count)
{
    if (!sem || initial_count > max_count) {
        return RTOS_ERR_INVALID_PARAM;
    }
    sem->count = initial_count;
    sem->max_count = max_count;
    rtos_list_init(&sem->wait_list);
    return RTOS_OK;
}

rtos_err_t rtos_semaphore_take(rtos_semaphore_t *sem, rtos_tick_t timeout)
{
    if (!sem) return RTOS_ERR_INVALID_PARAM;

    rtos_port_enter_critical();

    if (sem->count > 0) {
        sem->count--;
        rtos_port_exit_critical();
        return RTOS_OK;
    }

    if (timeout == RTOS_NO_WAIT) {
        rtos_port_exit_critical();
        return RTOS_ERR_TIMEOUT;
    }

    /* Block current task */
    rtos_tcb_t *tcb = rtos_scheduler_get_current();
    if (!tcb) {
        rtos_port_exit_critical();
        return RTOS_ERR_INVALID_PARAM;
    }

    rtos_scheduler_unready(tcb);
    tcb->state = TASK_STATE_BLOCKED;
    tcb->block_obj = sem;
    tcb->block_result = RTOS_OK;
    rtos_list_insert_tail(&sem->wait_list, &tcb->state_node);

    if (timeout != RTOS_WAIT_FOREVER) {
        rtos_scheduler_delay_task(tcb, timeout);
    }

    rtos_port_exit_critical();
    rtos_scheduler_reschedule();

    /* Resumed here after unblock */
    rtos_port_enter_critical();
    tcb->block_obj = NULL;

    /* Check if we were woken by timeout */
    if (tcb->block_result == RTOS_ERR_TIMEOUT) {
        /* Remove from wait list if still there */
        if (tcb->state_node.next) {
            rtos_list_remove(&sem->wait_list, &tcb->state_node);
        }
        rtos_port_exit_critical();
        return RTOS_ERR_TIMEOUT;
    }

    rtos_port_exit_critical();
    return RTOS_OK;
}

rtos_err_t rtos_semaphore_give(rtos_semaphore_t *sem)
{
    if (!sem) return RTOS_ERR_INVALID_PARAM;

    rtos_port_enter_critical();

    /* Wake highest priority waiting task */
    if (!rtos_list_empty(&sem->wait_list)) {
        /* Find highest priority waiter */
        rtos_list_node_t *best_node = NULL;
        rtos_tcb_t *best_tcb = NULL;
        rtos_list_node_t *node = sem->wait_list.head.next;

        while (node != &sem->wait_list.head) {
            rtos_tcb_t *tcb = RTOS_CONTAINER_OF(node, rtos_tcb_t, state_node);
            if (!best_tcb || tcb->priority > best_tcb->priority) {
                best_tcb = tcb;
                best_node = node;
            }
            node = node->next;
        }

        if (best_node) {
            rtos_list_remove(&sem->wait_list, best_node);
            best_tcb->block_result = RTOS_OK;
            best_tcb->state = TASK_STATE_READY;
            best_tcb->time_slice = RTOS_TIME_SLICE_TICKS;
            rtos_scheduler_ready(best_tcb);

            rtos_port_exit_critical();
            rtos_scheduler_reschedule();
            return RTOS_OK;
        }
    }

    if (sem->count < sem->max_count) {
        sem->count++;
        rtos_port_exit_critical();
        return RTOS_OK;
    }

    rtos_port_exit_critical();
    return RTOS_ERR_FULL;
}

uint32_t rtos_semaphore_get_count(rtos_semaphore_t *sem)
{
    if (!sem) return 0;
    return sem->count;
}
