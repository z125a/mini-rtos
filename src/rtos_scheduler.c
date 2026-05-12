#include "rtos_scheduler.h"
#include "rtos_port.h"
#include "rtos_timer.h"
#include <stdio.h>
#include <string.h>

/* Ready lists: one per priority level */
static rtos_list_t ready_lists[RTOS_MAX_PRIORITIES];

/* Bitmap of priorities that have ready tasks */
static uint32_t ready_bitmap = 0;

/* Delay list: tasks waiting for tick expiry */
static rtos_list_t delay_list;

/* Current running task */
static rtos_tcb_t *current_task = NULL;

/* Scheduler running flag */
static bool scheduler_running = false;

/* Current tick count */
static rtos_tick_t tick_count = 0;

/* Idle task TCB and function */
static rtos_tcb_t idle_tcb;
static bool idle_created = false;

static void idle_task_func(void *param)
{
    (void)param;
    while (1) {
        /* Idle: just yield */
        rtos_task_yield();
    }
}

void rtos_scheduler_init(void)
{
    for (int i = 0; i < RTOS_MAX_PRIORITIES; i++) {
        rtos_list_init(&ready_lists[i]);
    }
    rtos_list_init(&delay_list);
    ready_bitmap = 0;
    current_task = NULL;
    scheduler_running = false;
    tick_count = 0;
}

/* Find highest priority with ready tasks using bitmap */
static int find_highest_priority(void)
{
    if (ready_bitmap == 0) return -1;
    /* Find highest set bit */
    for (int i = RTOS_MAX_PRIORITIES - 1; i >= 0; i--) {
        if (ready_bitmap & (1u << i)) {
            return i;
        }
    }
    return -1;
}

void rtos_scheduler_ready(rtos_tcb_t *tcb)
{
    if (!tcb || tcb->priority >= RTOS_MAX_PRIORITIES) return;

    tcb->state = TASK_STATE_READY;
    rtos_list_insert_tail(&ready_lists[tcb->priority], &tcb->state_node);
    ready_bitmap |= (1u << tcb->priority);
}

void rtos_scheduler_unready(rtos_tcb_t *tcb)
{
    if (!tcb || tcb->state_node.next == NULL) return;

    rtos_list_remove(&ready_lists[tcb->priority], &tcb->state_node);
    if (rtos_list_empty(&ready_lists[tcb->priority])) {
        ready_bitmap &= ~(1u << tcb->priority);
    }
}

void rtos_scheduler_reschedule(void)
{
    rtos_port_enter_critical();

    int highest = find_highest_priority();
    if (highest < 0) {
        rtos_port_exit_critical();
        return;
    }

    rtos_list_node_t *node = rtos_list_first(&ready_lists[highest]);
    if (!node) {
        rtos_port_exit_critical();
        return;
    }

    rtos_tcb_t *next_task = RTOS_CONTAINER_OF(node, rtos_tcb_t, state_node);
    rtos_tcb_t *prev_task = current_task;

    if (next_task == current_task) {
        rtos_port_exit_critical();
        return;
    }

    /* Move current task back to ready if it's still runnable */
    if (prev_task && prev_task->state == TASK_STATE_RUNNING) {
        prev_task->state = TASK_STATE_READY;
    }

    /* Remove next task from ready list and mark running */
    rtos_scheduler_unready(next_task);
    next_task->state = TASK_STATE_RUNNING;
    next_task->time_slice = RTOS_TIME_SLICE_TICKS;
    current_task = next_task;

    rtos_port_exit_critical();

    /* Perform context switch */
    if (prev_task && prev_task->port_ctx && prev_task->state != TASK_STATE_DELETED) {
        /* Re-add prev to ready list if it was running */
        if (prev_task->state == TASK_STATE_READY) {
            rtos_port_enter_critical();
            rtos_scheduler_ready(prev_task);
            rtos_port_exit_critical();
        }
        rtos_port_context_switch(prev_task->port_ctx, next_task->port_ctx);
    } else {
        rtos_port_task_resume(next_task->port_ctx);
        if (prev_task && prev_task->port_ctx &&
            prev_task->state != TASK_STATE_DELETED) {
            rtos_port_task_suspend(prev_task->port_ctx);
        }
    }
}

static void process_delay_list(void)
{
    rtos_list_node_t *node = delay_list.head.next;
    while (node != &delay_list.head) {
        rtos_list_node_t *next = node->next;
        rtos_tcb_t *tcb = RTOS_CONTAINER_OF(node, rtos_tcb_t, delay_node);

        if (tick_count >= tcb->delay_until) {
            rtos_list_remove(&delay_list, &tcb->delay_node);
            tcb->state = TASK_STATE_READY;
            tcb->time_slice = RTOS_TIME_SLICE_TICKS;
            tcb->block_result = RTOS_ERR_TIMEOUT;
            rtos_scheduler_ready(tcb);
        }
        node = next;
    }
}

void rtos_scheduler_tick(void)
{
    if (!scheduler_running) return;

    rtos_port_enter_critical();

    tick_count++;

    /* Process delayed tasks */
    process_delay_list();

    /* Process software timers */
    rtos_timer_tick();

    /* Time slice for current task */
    if (current_task) {
        if (current_task->time_slice > 0) {
            current_task->time_slice--;
        }
        if (current_task->time_slice == 0) {
            /* Time slice expired: round-robin among same priority */
            current_task->time_slice = RTOS_TIME_SLICE_TICKS;
            int prio = current_task->priority;
            if (!rtos_list_empty(&ready_lists[prio])) {
                /* There are other tasks at same priority, yield */
                rtos_port_exit_critical();
                rtos_scheduler_reschedule();
                return;
            }
        }

        /* Check if a higher priority task became ready */
        int highest = find_highest_priority();
        if (highest > (int)current_task->priority) {
            rtos_port_exit_critical();
            rtos_scheduler_reschedule();
            return;
        }
    }

    rtos_port_exit_critical();
}

void rtos_scheduler_delay_task(rtos_tcb_t *tcb, rtos_tick_t ticks)
{
    tcb->delay_until = tick_count + ticks;
    tcb->state = TASK_STATE_BLOCKED;
    rtos_list_insert_tail(&delay_list, &tcb->delay_node);
}

void rtos_scheduler_start(void)
{
    /* Create idle task */
    if (!idle_created) {
        memset(&idle_tcb, 0, sizeof(idle_tcb));
        strncpy(idle_tcb.name, "idle", RTOS_TASK_NAME_LEN);
        idle_tcb.priority = RTOS_IDLE_TASK_PRIORITY;
        idle_tcb.base_priority = RTOS_IDLE_TASK_PRIORITY;
        idle_tcb.state = TASK_STATE_READY;
        idle_tcb.time_slice = RTOS_TIME_SLICE_TICKS;
        idle_tcb.port_ctx = rtos_port_task_create(idle_task_func, NULL,
                                                   RTOS_DEFAULT_STACK_SIZE);
        rtos_scheduler_ready(&idle_tcb);
        idle_created = true;
    }

    scheduler_running = true;
    rtos_port_start_tick();

    printf("[MiniRTOS] Scheduler started\n");

    /* Pick the first task to run */
    rtos_scheduler_reschedule();

    /* In POSIX simulation, the main thread waits here */
    while (scheduler_running) {
        rtos_port_task_suspend(NULL); /* Main thread sleeps */
    }
}

rtos_tcb_t *rtos_scheduler_get_current(void)
{
    return current_task;
}

void rtos_scheduler_set_current(rtos_tcb_t *tcb)
{
    current_task = tcb;
}

bool rtos_scheduler_is_running(void)
{
    return scheduler_running;
}
