#ifndef RTOS_SEMAPHORE_H
#define RTOS_SEMAPHORE_H

#include "rtos_types.h"

typedef struct {
    uint32_t     count;
    uint32_t     max_count;
    rtos_list_t  wait_list;   /* Tasks waiting to acquire */
} rtos_semaphore_t;

/* Create a counting semaphore */
rtos_err_t rtos_semaphore_create(rtos_semaphore_t *sem, uint32_t max_count,
                                  uint32_t initial_count);

/* Take (acquire) semaphore with timeout */
rtos_err_t rtos_semaphore_take(rtos_semaphore_t *sem, rtos_tick_t timeout);

/* Give (release) semaphore */
rtos_err_t rtos_semaphore_give(rtos_semaphore_t *sem);

/* Get current count */
uint32_t rtos_semaphore_get_count(rtos_semaphore_t *sem);

#endif /* RTOS_SEMAPHORE_H */
