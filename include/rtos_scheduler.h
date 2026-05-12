#ifndef RTOS_SCHEDULER_H
#define RTOS_SCHEDULER_H

#include "rtos_types.h"
#include "rtos_task.h"

/* Initialize the scheduler (call before creating tasks) */
void rtos_scheduler_init(void);

/* Start the scheduler (does not return) */
void rtos_scheduler_start(void);

/* Add a task to the ready list */
void rtos_scheduler_ready(rtos_tcb_t *tcb);

/* Remove a task from the ready list */
void rtos_scheduler_unready(rtos_tcb_t *tcb);

/* Trigger a reschedule (find highest priority ready task and switch) */
void rtos_scheduler_reschedule(void);

/* Called from tick interrupt */
void rtos_scheduler_tick(void);

/* Add task to delay list */
void rtos_scheduler_delay_task(rtos_tcb_t *tcb, rtos_tick_t ticks);

/* Get the current running task */
rtos_tcb_t *rtos_scheduler_get_current(void);

/* Set the current running task (used by port layer) */
void rtos_scheduler_set_current(rtos_tcb_t *tcb);

/* Check if scheduler is running */
bool rtos_scheduler_is_running(void);

#endif /* RTOS_SCHEDULER_H */
