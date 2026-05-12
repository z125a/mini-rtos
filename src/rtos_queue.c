#include "rtos_queue.h"
#include "rtos_scheduler.h"
#include "rtos_port.h"
#include <string.h>

rtos_err_t rtos_queue_create(rtos_queue_t *queue, uint32_t item_size,
                              uint32_t capacity, void *buffer)
{
    if (!queue || !buffer || item_size == 0 || capacity == 0) {
        return RTOS_ERR_INVALID_PARAM;
    }

    queue->buffer = (uint8_t *)buffer;
    queue->item_size = item_size;
    queue->capacity = capacity;
    queue->count = 0;
    queue->head = 0;
    queue->tail = 0;
    rtos_list_init(&queue->send_wait);
    rtos_list_init(&queue->recv_wait);
    return RTOS_OK;
}

rtos_err_t rtos_queue_send(rtos_queue_t *queue, const void *item,
                            rtos_tick_t timeout)
{
    if (!queue || !item) return RTOS_ERR_INVALID_PARAM;

    rtos_port_enter_critical();

    if (queue->count < queue->capacity) {
        /* Copy item into ring buffer */
        memcpy(queue->buffer + queue->tail * queue->item_size,
               item, queue->item_size);
        queue->tail = (queue->tail + 1) % queue->capacity;
        queue->count++;

        /* Wake a receiver if any */
        if (!rtos_list_empty(&queue->recv_wait)) {
            rtos_list_node_t *node = rtos_list_first(&queue->recv_wait);
            rtos_tcb_t *tcb = RTOS_CONTAINER_OF(node, rtos_tcb_t, state_node);
            rtos_list_remove(&queue->recv_wait, node);
            tcb->block_result = RTOS_OK;
            tcb->state = TASK_STATE_READY;
            tcb->time_slice = RTOS_TIME_SLICE_TICKS;
            rtos_scheduler_ready(tcb);

            rtos_port_exit_critical();
            rtos_scheduler_reschedule();
            return RTOS_OK;
        }

        rtos_port_exit_critical();
        return RTOS_OK;
    }

    /* Queue full */
    if (timeout == RTOS_NO_WAIT) {
        rtos_port_exit_critical();
        return RTOS_ERR_FULL;
    }

    rtos_tcb_t *tcb = rtos_scheduler_get_current();
    if (!tcb) {
        rtos_port_exit_critical();
        return RTOS_ERR_INVALID_PARAM;
    }

    rtos_scheduler_unready(tcb);
    tcb->state = TASK_STATE_BLOCKED;
    tcb->block_obj = queue;
    tcb->block_result = RTOS_OK;
    rtos_list_insert_tail(&queue->send_wait, &tcb->state_node);

    if (timeout != RTOS_WAIT_FOREVER) {
        rtos_scheduler_delay_task(tcb, timeout);
    }

    rtos_port_exit_critical();
    rtos_scheduler_reschedule();

    /* Resumed */
    if (tcb->block_result == RTOS_ERR_TIMEOUT) {
        rtos_port_enter_critical();
        if (tcb->state_node.next) {
            rtos_list_remove(&queue->send_wait, &tcb->state_node);
        }
        rtos_port_exit_critical();
        return RTOS_ERR_TIMEOUT;
    }

    /* Retry send after being woken */
    return rtos_queue_send(queue, item, RTOS_NO_WAIT);
}

rtos_err_t rtos_queue_receive(rtos_queue_t *queue, void *item,
                               rtos_tick_t timeout)
{
    if (!queue || !item) return RTOS_ERR_INVALID_PARAM;

    rtos_port_enter_critical();

    if (queue->count > 0) {
        memcpy(item, queue->buffer + queue->head * queue->item_size,
               queue->item_size);
        queue->head = (queue->head + 1) % queue->capacity;
        queue->count--;

        /* Wake a sender if any */
        if (!rtos_list_empty(&queue->send_wait)) {
            rtos_list_node_t *node = rtos_list_first(&queue->send_wait);
            rtos_tcb_t *tcb = RTOS_CONTAINER_OF(node, rtos_tcb_t, state_node);
            rtos_list_remove(&queue->send_wait, node);
            tcb->block_result = RTOS_OK;
            tcb->state = TASK_STATE_READY;
            tcb->time_slice = RTOS_TIME_SLICE_TICKS;
            rtos_scheduler_ready(tcb);

            rtos_port_exit_critical();
            rtos_scheduler_reschedule();
            return RTOS_OK;
        }

        rtos_port_exit_critical();
        return RTOS_OK;
    }

    /* Queue empty */
    if (timeout == RTOS_NO_WAIT) {
        rtos_port_exit_critical();
        return RTOS_ERR_EMPTY;
    }

    rtos_tcb_t *tcb = rtos_scheduler_get_current();
    if (!tcb) {
        rtos_port_exit_critical();
        return RTOS_ERR_INVALID_PARAM;
    }

    rtos_scheduler_unready(tcb);
    tcb->state = TASK_STATE_BLOCKED;
    tcb->block_obj = queue;
    tcb->block_result = RTOS_OK;
    rtos_list_insert_tail(&queue->recv_wait, &tcb->state_node);

    if (timeout != RTOS_WAIT_FOREVER) {
        rtos_scheduler_delay_task(tcb, timeout);
    }

    rtos_port_exit_critical();
    rtos_scheduler_reschedule();

    /* Resumed */
    if (tcb->block_result == RTOS_ERR_TIMEOUT) {
        rtos_port_enter_critical();
        if (tcb->state_node.next) {
            rtos_list_remove(&queue->recv_wait, &tcb->state_node);
        }
        rtos_port_exit_critical();
        return RTOS_ERR_TIMEOUT;
    }

    return rtos_queue_receive(queue, item, RTOS_NO_WAIT);
}

rtos_err_t rtos_queue_peek(rtos_queue_t *queue, void *item)
{
    if (!queue || !item) return RTOS_ERR_INVALID_PARAM;

    rtos_port_enter_critical();
    if (queue->count == 0) {
        rtos_port_exit_critical();
        return RTOS_ERR_EMPTY;
    }
    memcpy(item, queue->buffer + queue->head * queue->item_size,
           queue->item_size);
    rtos_port_exit_critical();
    return RTOS_OK;
}

uint32_t rtos_queue_count(rtos_queue_t *queue)
{
    if (!queue) return 0;
    return queue->count;
}

bool rtos_queue_is_full(rtos_queue_t *queue)
{
    if (!queue) return true;
    return queue->count >= queue->capacity;
}
