#ifndef RTOS_TYPES_H
#define RTOS_TYPES_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include "rtos_config.h"

/* Tick type */
typedef uint32_t rtos_tick_t;

/* Task handle */
typedef struct rtos_tcb *rtos_task_handle_t;

/* Task function prototype */
typedef void (*rtos_task_func_t)(void *param);

/* Task states */
typedef enum {
    TASK_STATE_READY,
    TASK_STATE_RUNNING,
    TASK_STATE_BLOCKED,
    TASK_STATE_SUSPENDED,
    TASK_STATE_DELETED
} rtos_task_state_t;

/* Return codes */
typedef enum {
    RTOS_OK = 0,
    RTOS_ERR_NO_MEMORY,
    RTOS_ERR_INVALID_PARAM,
    RTOS_ERR_TIMEOUT,
    RTOS_ERR_FULL,
    RTOS_ERR_EMPTY,
    RTOS_ERR_NOT_FOUND,
    RTOS_ERR_ISR_CONTEXT,
} rtos_err_t;

/* Wait mode for blocking operations */
#define RTOS_NO_WAIT        ((rtos_tick_t)0)
#define RTOS_WAIT_FOREVER   ((rtos_tick_t)0xFFFFFFFF)

/* Linked list node (intrusive) */
typedef struct rtos_list_node {
    struct rtos_list_node *next;
    struct rtos_list_node *prev;
} rtos_list_node_t;

/* Linked list head */
typedef struct {
    rtos_list_node_t head;
    uint32_t         count;
} rtos_list_t;

/* ---- Inline list helpers ---- */

static inline void rtos_list_init(rtos_list_t *list)
{
    list->head.next = &list->head;
    list->head.prev = &list->head;
    list->count = 0;
}

static inline bool rtos_list_empty(const rtos_list_t *list)
{
    return list->count == 0;
}

static inline void rtos_list_insert_tail(rtos_list_t *list, rtos_list_node_t *node)
{
    node->prev = list->head.prev;
    node->next = &list->head;
    list->head.prev->next = node;
    list->head.prev = node;
    list->count++;
}

static inline void rtos_list_remove(rtos_list_t *list, rtos_list_node_t *node)
{
    node->prev->next = node->next;
    node->next->prev = node->prev;
    node->next = NULL;
    node->prev = NULL;
    list->count--;
}

static inline rtos_list_node_t *rtos_list_first(const rtos_list_t *list)
{
    if (rtos_list_empty(list)) return NULL;
    return list->head.next;
}

/* Get the struct that contains this list node */
#define RTOS_CONTAINER_OF(ptr, type, member) \
    ((type *)((char *)(ptr) - offsetof(type, member)))

#endif /* RTOS_TYPES_H */
