#include "mini_rtos.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

/*
 * Integration test: verifies multi-task creation, scheduling, and
 * synchronization primitives work together.
 *
 * Strategy: Use a high-priority coordinator task that drives the test
 * by yielding to lower-priority workers, avoiding tick-timer timing
 * dependencies that are unreliable under POSIX simulation.
 */

static rtos_mutex_t mutex;
static volatile int shared_counter = 0;
static rtos_queue_t queue;
static uint32_t queue_buf[8];

/* Worker: increments counter under mutex, sends result to queue */
static void worker_func(void *param)
{
    int id = *(int *)param;

    for (int i = 0; i < 3; i++) {
        rtos_mutex_lock(&mutex, RTOS_WAIT_FOREVER);
        shared_counter++;
        int val = shared_counter;
        rtos_mutex_unlock(&mutex);

        /* Send (id, val) packed as single uint32 */
        uint32_t msg = (uint32_t)((id << 16) | (val & 0xFFFF));
        rtos_queue_send(&queue, &msg, RTOS_WAIT_FOREVER);

        rtos_task_yield();
    }

    /* Signal done by sending sentinel */
    uint32_t done = (uint32_t)((id << 16) | 0xFFFF);
    rtos_queue_send(&queue, &done, RTOS_WAIT_FOREVER);

    while (1) rtos_task_yield();
}

static void test_runner(void *param)
{
    (void)param;

    int workers_done = 0;
    int msg_count = 0;

    while (workers_done < 2) {
        uint32_t msg;
        rtos_err_t err = rtos_queue_receive(&queue, &msg, RTOS_WAIT_FOREVER);
        assert(err == RTOS_OK);

        uint16_t val = msg & 0xFFFF;
        if (val == 0xFFFF) {
            workers_done++;
        } else {
            msg_count++;
        }
    }

    printf("  shared_counter = %d (expected 6)\n", shared_counter);
    printf("  messages received = %d (expected 6)\n", msg_count);
    assert(shared_counter == 6); /* 2 workers x 3 iterations */
    assert(msg_count == 6);

    printf("  PASS: multi-task mutex + queue integration\n");
    printf("All integration tests PASSED\n");

    exit(0);
}

int main(void)
{
    printf("=== Integration Tests ===\n");

    rtos_port_init();
    rtos_mem_init();
    rtos_scheduler_init();
    rtos_timer_service_init();

    rtos_mutex_create(&mutex);
    rtos_queue_create(&queue, sizeof(uint32_t), 8, queue_buf);

    static int id_a = 1, id_b = 2;
    rtos_task_handle_t ha, hb, hr;

    /* Test runner at highest priority — blocks on queue receive,
       allowing workers to run when runner is blocked */
    rtos_task_create(&hr, "runner", test_runner, NULL, 5, 0);
    rtos_task_create(&ha, "worker_a", worker_func, &id_a, 3, 0);
    rtos_task_create(&hb, "worker_b", worker_func, &id_b, 4, 0);

    rtos_scheduler_start();

    return 1;
}
