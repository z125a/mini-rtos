#include "rtos_task.h"
#include "rtos_scheduler.h"
#include "rtos_port.h"
#include <string.h>
#include <stdio.h>

static rtos_tcb_t task_pool[RTOS_MAX_TASKS];
static bool task_used[RTOS_MAX_TASKS];

static rtos_tcb_t *alloc_tcb(void)
{
    for (int i = 0; i < RTOS_MAX_TASKS; i++) {
        if (!task_used[i]) {
            task_used[i] = true;
            memset(&task_pool[i], 0, sizeof(rtos_tcb_t));
            task_pool[i].id = (uint8_t)i;
            return &task_pool[i];
        }
    }
    return NULL;
}

static void free_tcb(rtos_tcb_t *tcb)
{
    if (tcb && tcb->id < RTOS_MAX_TASKS) {
        task_used[tcb->id] = false;
    }
}

rtos_err_t rtos_task_create(rtos_task_handle_t *handle,
                            const char *name,
                            rtos_task_func_t func,
                            void *param,
                            uint8_t priority,
                            uint32_t stack_size)
{
    if (!func || priority >= RTOS_MAX_PRIORITIES) {
        return RTOS_ERR_INVALID_PARAM;
    }
    if (stack_size == 0) {
        stack_size = RTOS_DEFAULT_STACK_SIZE;
    }

    rtos_port_enter_critical();

    rtos_tcb_t *tcb = alloc_tcb();
    if (!tcb) {
        rtos_port_exit_critical();
        return RTOS_ERR_NO_MEMORY;
    }

    if (name) {
        strncpy(tcb->name, name, RTOS_TASK_NAME_LEN - 1);
        tcb->name[RTOS_TASK_NAME_LEN - 1] = '\0';
    }
    tcb->priority = priority;
    tcb->base_priority = priority;
    tcb->state = TASK_STATE_READY;
    tcb->delay_until = 0;
    tcb->time_slice = RTOS_TIME_SLICE_TICKS;
    tcb->block_obj = NULL;
    tcb->state_node.next = NULL;
    tcb->state_node.prev = NULL;
    tcb->delay_node.next = NULL;
    tcb->delay_node.prev = NULL;

    tcb->port_ctx = rtos_port_task_create(func, param, stack_size);
    if (!tcb->port_ctx) {
        free_tcb(tcb);
        rtos_port_exit_critical();
        return RTOS_ERR_NO_MEMORY;
    }

    if (handle) {
        *handle = tcb;
    }

    rtos_scheduler_ready(tcb);

    /* If scheduler is running and new task has higher priority, reschedule */
    if (rtos_scheduler_is_running()) {
        rtos_tcb_t *current = rtos_scheduler_get_current();
        if (current && tcb->priority > current->priority) {
            rtos_scheduler_reschedule();
        }
    }

    rtos_port_exit_critical();
    return RTOS_OK;
}

rtos_err_t rtos_task_delete(rtos_task_handle_t handle)
{
    rtos_port_enter_critical();

    rtos_tcb_t *tcb = handle ? handle : rtos_scheduler_get_current();
    if (!tcb) {
        rtos_port_exit_critical();
        return RTOS_ERR_INVALID_PARAM;
    }

    /* Remove from whatever list it's in */
    if (tcb->state == TASK_STATE_READY) {
        rtos_scheduler_unready(tcb);
    }

    tcb->state = TASK_STATE_DELETED;

    if (tcb->port_ctx) {
        rtos_port_task_destroy(tcb->port_ctx);
        tcb->port_ctx = NULL;
    }

    free_tcb(tcb);

    /* If deleting self, reschedule */
    if (tcb == rtos_scheduler_get_current()) {
        rtos_scheduler_set_current(NULL);
        rtos_port_exit_critical();
        rtos_scheduler_reschedule();
        return RTOS_OK; /* Won't reach here if deleting self */
    }

    rtos_port_exit_critical();
    return RTOS_OK;
}

rtos_err_t rtos_task_suspend(rtos_task_handle_t handle)
{
    rtos_port_enter_critical();

    rtos_tcb_t *tcb = handle ? handle : rtos_scheduler_get_current();
    if (!tcb) {
        rtos_port_exit_critical();
        return RTOS_ERR_INVALID_PARAM;
    }

    if (tcb->state == TASK_STATE_READY) {
        rtos_scheduler_unready(tcb);
    }
    tcb->state = TASK_STATE_SUSPENDED;

    if (tcb == rtos_scheduler_get_current()) {
        rtos_port_exit_critical();
        rtos_scheduler_reschedule();
        return RTOS_OK;
    }

    rtos_port_exit_critical();
    return RTOS_OK;
}

rtos_err_t rtos_task_resume(rtos_task_handle_t handle)
{
    if (!handle) return RTOS_ERR_INVALID_PARAM;

    rtos_port_enter_critical();

    rtos_tcb_t *tcb = handle;
    if (tcb->state != TASK_STATE_SUSPENDED) {
        rtos_port_exit_critical();
        return RTOS_ERR_INVALID_PARAM;
    }

    tcb->state = TASK_STATE_READY;
    tcb->time_slice = RTOS_TIME_SLICE_TICKS;
    rtos_scheduler_ready(tcb);

    rtos_tcb_t *current = rtos_scheduler_get_current();
    if (current && tcb->priority > current->priority) {
        rtos_port_exit_critical();
        rtos_scheduler_reschedule();
        return RTOS_OK;
    }

    rtos_port_exit_critical();
    return RTOS_OK;
}

void rtos_task_delay(rtos_tick_t ticks)
{
    if (ticks == 0) return;

    rtos_port_enter_critical();

    rtos_tcb_t *tcb = rtos_scheduler_get_current();
    if (!tcb) {
        rtos_port_exit_critical();
        return;
    }

    rtos_scheduler_unready(tcb);
    tcb->state = TASK_STATE_BLOCKED;
    rtos_scheduler_delay_task(tcb, ticks);

    rtos_port_exit_critical();
    rtos_scheduler_reschedule();
}

rtos_err_t rtos_task_set_priority(rtos_task_handle_t handle, uint8_t new_priority)
{
    if (new_priority >= RTOS_MAX_PRIORITIES) {
        return RTOS_ERR_INVALID_PARAM;
    }

    rtos_port_enter_critical();

    rtos_tcb_t *tcb = handle ? handle : rtos_scheduler_get_current();
    if (!tcb) {
        rtos_port_exit_critical();
        return RTOS_ERR_INVALID_PARAM;
    }

    tcb->base_priority = new_priority;
    if (new_priority > tcb->priority || tcb->priority == tcb->base_priority) {
        /* Re-insert in ready list with new priority */
        if (tcb->state == TASK_STATE_READY) {
            rtos_scheduler_unready(tcb);
            tcb->priority = new_priority;
            rtos_scheduler_ready(tcb);
        } else {
            tcb->priority = new_priority;
        }
    }

    if (rtos_scheduler_is_running()) {
        rtos_port_exit_critical();
        rtos_scheduler_reschedule();
        return RTOS_OK;
    }

    rtos_port_exit_critical();
    return RTOS_OK;
}

rtos_task_handle_t rtos_task_get_current(void)
{
    return rtos_scheduler_get_current();
}

void rtos_task_yield(void)
{
    rtos_port_enter_critical();
    rtos_tcb_t *tcb = rtos_scheduler_get_current();
    if (tcb) {
        tcb->time_slice = 0; /* Force time slice expiry */
    }
    rtos_port_exit_critical();
    rtos_scheduler_reschedule();
}
