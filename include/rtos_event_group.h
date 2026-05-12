#ifndef RTOS_EVENT_GROUP_H
#define RTOS_EVENT_GROUP_H

#include "rtos_types.h"

typedef struct {
    uint32_t     bits;        /* Current event bits */
    rtos_list_t  wait_list;   /* Tasks waiting for events */
} rtos_event_group_t;

/* Create an event group */
rtos_err_t rtos_event_group_create(rtos_event_group_t *eg);

/* Set event bits (may wake waiting tasks) */
uint32_t rtos_event_group_set(rtos_event_group_t *eg, uint32_t bits_to_set);

/* Clear event bits */
uint32_t rtos_event_group_clear(rtos_event_group_t *eg, uint32_t bits_to_clear);

/* Wait for event bits
 * wait_all: true = AND (all bits), false = OR (any bit)
 * auto_clear: true = clear matched bits on return
 */
uint32_t rtos_event_group_wait(rtos_event_group_t *eg, uint32_t bits_to_wait,
                                bool wait_all, bool auto_clear,
                                rtos_tick_t timeout);

/* Get current bits */
uint32_t rtos_event_group_get(rtos_event_group_t *eg);

#endif /* RTOS_EVENT_GROUP_H */
