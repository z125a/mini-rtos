#ifndef RTOS_MUTEX_H
#define RTOS_MUTEX_H

#include "rtos_types.h"
#include "rtos_task.h"

typedef struct {
    rtos_tcb_t  *owner;       /* Task that holds the mutex */
    uint32_t     lock_count;  /* Recursive lock count */
    rtos_list_t  wait_list;   /* Tasks waiting to acquire */
} rtos_mutex_t;

/* Create a mutex (supports priority inheritance) */
rtos_err_t rtos_mutex_create(rtos_mutex_t *mutex);

/* Lock mutex with timeout */
rtos_err_t rtos_mutex_lock(rtos_mutex_t *mutex, rtos_tick_t timeout);

/* Unlock mutex */
rtos_err_t rtos_mutex_unlock(rtos_mutex_t *mutex);

#endif /* RTOS_MUTEX_H */
