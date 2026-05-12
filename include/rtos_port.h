#ifndef RTOS_PORT_H
#define RTOS_PORT_H

#include "rtos_types.h"
#include "rtos_task.h"

/* rtos_port_context_t is forward-declared in rtos_task.h */

/* Initialize the port layer (tick timer, etc.) */
void rtos_port_init(void);

/* Create a port-level context for a task. Returns opaque pointer. */
rtos_port_context_t *rtos_port_task_create(rtos_task_func_t func, void *param,
                                            uint32_t stack_size);

/* Destroy a port-level context */
void rtos_port_task_destroy(rtos_port_context_t *ctx);

/* Switch context: suspend 'from' and resume 'to' */
void rtos_port_context_switch(rtos_port_context_t *from,
                               rtos_port_context_t *to);

/* Resume a task that has never run yet or was suspended */
void rtos_port_task_resume(rtos_port_context_t *ctx);

/* Suspend the calling task (blocks until resumed) */
void rtos_port_task_suspend(rtos_port_context_t *ctx);

/* Enter critical section (disable scheduling / tick) */
void rtos_port_enter_critical(void);

/* Exit critical section */
void rtos_port_exit_critical(void);

/* Start the tick timer */
void rtos_port_start_tick(void);

/* Stop the tick timer */
void rtos_port_stop_tick(void);

/* Get current tick count */
rtos_tick_t rtos_port_get_tick(void);

/* Called by port tick handler — defined in scheduler */
extern void rtos_scheduler_tick(void);

#endif /* RTOS_PORT_H */
