#include "rtos_mutex.h"
#include "rtos_scheduler.h"
#include "rtos_port.h"

rtos_err_t rtos_mutex_create(rtos_mutex_t *mutex)
{
    if (!mutex) return RTOS_ERR_INVALID_PARAM;

    mutex->owner = NULL;
    mutex->lock_count = 0;
    rtos_list_init(&mutex->wait_list);
    return RTOS_OK;
}

rtos_err_t rtos_mutex_lock(rtos_mutex_t *mutex, rtos_tick_t timeout)
{
    if (!mutex) return RTOS_ERR_INVALID_PARAM;

    rtos_port_enter_critical();

    rtos_tcb_t *tcb = rtos_scheduler_get_current();
    if (!tcb) {
        rtos_port_exit_critical();
        return RTOS_ERR_INVALID_PARAM;
    }

    /* Recursive lock */
    if (mutex->owner == tcb) {
        mutex->lock_count++;
        rtos_port_exit_critical();
        return RTOS_OK;
    }

    /* Mutex is free */
    if (!mutex->owner) {
        mutex->owner = tcb;
        mutex->lock_count = 1;
        rtos_port_exit_critical();
        return RTOS_OK;
    }

    /* Mutex is held by another task */
    if (timeout == RTOS_NO_WAIT) {
        rtos_port_exit_critical();
        return RTOS_ERR_TIMEOUT;
    }

    /* Priority inheritance: boost owner if needed */
    if (mutex->owner->priority < tcb->priority) {
        /* Temporarily raise owner's priority */
        if (mutex->owner->state == TASK_STATE_READY) {
            rtos_scheduler_unready(mutex->owner);
            mutex->owner->priority = tcb->priority;
            rtos_scheduler_ready(mutex->owner);
        } else {
            mutex->owner->priority = tcb->priority;
        }
    }

    /* Block current task */
    rtos_scheduler_unready(tcb);
    tcb->state = TASK_STATE_BLOCKED;
    tcb->block_obj = mutex;
    tcb->block_result = RTOS_OK;
    rtos_list_insert_tail(&mutex->wait_list, &tcb->state_node);

    if (timeout != RTOS_WAIT_FOREVER) {
        rtos_scheduler_delay_task(tcb, timeout);
    }

    rtos_port_exit_critical();
    rtos_scheduler_reschedule();

    /* Resumed here */
    rtos_port_enter_critical();
    tcb->block_obj = NULL;

    if (tcb->block_result == RTOS_ERR_TIMEOUT) {
        if (tcb->state_node.next) {
            rtos_list_remove(&mutex->wait_list, &tcb->state_node);
        }
        rtos_port_exit_critical();
        return RTOS_ERR_TIMEOUT;
    }

    rtos_port_exit_critical();
    return RTOS_OK;
}

rtos_err_t rtos_mutex_unlock(rtos_mutex_t *mutex)
{
    if (!mutex) return RTOS_ERR_INVALID_PARAM;

    rtos_port_enter_critical();

    rtos_tcb_t *tcb = rtos_scheduler_get_current();
    if (!tcb || mutex->owner != tcb) {
        rtos_port_exit_critical();
        return RTOS_ERR_INVALID_PARAM;
    }

    mutex->lock_count--;
    if (mutex->lock_count > 0) {
        rtos_port_exit_critical();
        return RTOS_OK;
    }

    /* Restore original priority if it was inherited */
    if (tcb->priority != tcb->base_priority) {
        if (tcb->state == TASK_STATE_RUNNING) {
            tcb->priority = tcb->base_priority;
        } else if (tcb->state == TASK_STATE_READY) {
            rtos_scheduler_unready(tcb);
            tcb->priority = tcb->base_priority;
            rtos_scheduler_ready(tcb);
        }
    }

    mutex->owner = NULL;

    /* Wake highest priority waiter */
    if (!rtos_list_empty(&mutex->wait_list)) {
        rtos_list_node_t *best_node = NULL;
        rtos_tcb_t *best_tcb = NULL;
        rtos_list_node_t *node = mutex->wait_list.head.next;

        while (node != &mutex->wait_list.head) {
            rtos_tcb_t *t = RTOS_CONTAINER_OF(node, rtos_tcb_t, state_node);
            if (!best_tcb || t->priority > best_tcb->priority) {
                best_tcb = t;
                best_node = node;
            }
            node = node->next;
        }

        if (best_node) {
            rtos_list_remove(&mutex->wait_list, best_node);
            mutex->owner = best_tcb;
            mutex->lock_count = 1;
            best_tcb->block_result = RTOS_OK;
            best_tcb->state = TASK_STATE_READY;
            best_tcb->time_slice = RTOS_TIME_SLICE_TICKS;
            rtos_scheduler_ready(best_tcb);

            rtos_port_exit_critical();
            rtos_scheduler_reschedule();
            return RTOS_OK;
        }
    }

    rtos_port_exit_critical();
    return RTOS_OK;
}
