#ifndef RTOS_TASK_H
#define RTOS_TASK_H

#include "rtos_types.h"

/* Forward declaration of port context */
typedef struct rtos_port_context rtos_port_context_t;

/* Task Control Block */
typedef struct rtos_tcb {
    char                name[RTOS_TASK_NAME_LEN];
    uint8_t             priority;       /* Current priority (may be inherited) */
    uint8_t             base_priority;  /* Original priority */
    rtos_task_state_t   state;
    rtos_tick_t         delay_until;    /* Tick count when delay expires */
    rtos_tick_t         time_slice;     /* Remaining time slice ticks */
    rtos_list_node_t    state_node;     /* Node in ready/blocked list */
    rtos_list_node_t    delay_node;     /* Node in delay list */
    void               *block_obj;      /* Object this task is blocked on */
    uint32_t            event_wait_bits; /* For event group waits */
    bool                event_wait_all;  /* AND vs OR wait */
    bool                event_auto_clear;
    rtos_err_t          block_result;   /* Result of blocking operation */
    rtos_port_context_t *port_ctx;      /* Port-layer context */
    uint8_t             id;             /* Task index */
} rtos_tcb_t;

/* Create a new task */
rtos_err_t rtos_task_create(rtos_task_handle_t *handle,
                            const char *name,
                            rtos_task_func_t func,
                            void *param,
                            uint8_t priority,
                            uint32_t stack_size);

/* Delete a task (NULL = delete self) */
rtos_err_t rtos_task_delete(rtos_task_handle_t handle);

/* Suspend a task (NULL = suspend self) */
rtos_err_t rtos_task_suspend(rtos_task_handle_t handle);

/* Resume a suspended task */
rtos_err_t rtos_task_resume(rtos_task_handle_t handle);

/* Delay the calling task for 'ticks' */
void rtos_task_delay(rtos_tick_t ticks);

/* Change task priority */
rtos_err_t rtos_task_set_priority(rtos_task_handle_t handle, uint8_t new_priority);

/* Get current task handle */
rtos_task_handle_t rtos_task_get_current(void);

/* Yield the CPU to another task of same priority */
void rtos_task_yield(void);

#endif /* RTOS_TASK_H */
