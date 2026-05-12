#ifndef RTOS_QUEUE_H
#define RTOS_QUEUE_H

#include "rtos_types.h"

typedef struct {
    uint8_t    *buffer;       /* Ring buffer storage */
    uint32_t    item_size;    /* Size of each item in bytes */
    uint32_t    capacity;     /* Max number of items */
    uint32_t    count;        /* Current number of items */
    uint32_t    head;         /* Read index */
    uint32_t    tail;         /* Write index */
    rtos_list_t send_wait;    /* Tasks waiting to send (queue full) */
    rtos_list_t recv_wait;    /* Tasks waiting to receive (queue empty) */
} rtos_queue_t;

/* Create a queue */
rtos_err_t rtos_queue_create(rtos_queue_t *queue, uint32_t item_size,
                              uint32_t capacity, void *buffer);

/* Send an item to the queue (copy semantics) */
rtos_err_t rtos_queue_send(rtos_queue_t *queue, const void *item,
                            rtos_tick_t timeout);

/* Receive an item from the queue */
rtos_err_t rtos_queue_receive(rtos_queue_t *queue, void *item,
                               rtos_tick_t timeout);

/* Peek at the front item without removing */
rtos_err_t rtos_queue_peek(rtos_queue_t *queue, void *item);

/* Get number of items in queue */
uint32_t rtos_queue_count(rtos_queue_t *queue);

/* Check if queue is full */
bool rtos_queue_is_full(rtos_queue_t *queue);

#endif /* RTOS_QUEUE_H */
