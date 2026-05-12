#include "mini_rtos.h"
#include <stdio.h>
#include <unistd.h>

/* Shared resources for demo */
static rtos_semaphore_t sem;
static rtos_mutex_t     mutex;
static rtos_queue_t     queue;
static uint32_t         queue_buf[8];
static rtos_event_group_t events;
static rtos_timer_t     heartbeat_timer;

static volatile int shared_counter = 0;

/* ---- Timer callback ---- */
static void heartbeat_cb(void *param)
{
    (void)param;
    static int beat = 0;
    printf("[Timer] Heartbeat #%d (tick=%u)\n", ++beat,
           rtos_port_get_tick());
}

/* ---- Task 1: Producer (sends to queue) ---- */
static void producer_task(void *param)
{
    (void)param;
    uint32_t msg = 0;

    while (1) {
        msg++;
        printf("[Producer] Sending msg=%u\n", msg);
        rtos_queue_send(&queue, &msg, RTOS_WAIT_FOREVER);
        rtos_task_delay(50); /* 500ms at 100Hz tick */
    }
}

/* ---- Task 2: Consumer (receives from queue) ---- */
static void consumer_task(void *param)
{
    (void)param;
    uint32_t msg;

    while (1) {
        rtos_err_t err = rtos_queue_receive(&queue, &msg, RTOS_WAIT_FOREVER);
        if (err == RTOS_OK) {
            printf("[Consumer] Received msg=%u\n", msg);
        }
        /* Signal event to task3 */
        rtos_event_group_set(&events, 0x01);
    }
}

/* ---- Task 3: Mutex + Event demo ---- */
static void worker_task(void *param)
{
    (void)param;

    while (1) {
        /* Wait for event from consumer */
        uint32_t bits = rtos_event_group_wait(&events, 0x01, false, true,
                                               RTOS_WAIT_FOREVER);
        printf("[Worker] Event received (bits=0x%x)\n", bits);

        /* Use mutex to protect shared counter */
        rtos_mutex_lock(&mutex, RTOS_WAIT_FOREVER);
        shared_counter++;
        printf("[Worker] Counter=%d (mutex protected)\n", shared_counter);
        rtos_mutex_unlock(&mutex);

        /* Use semaphore */
        rtos_semaphore_give(&sem);
    }
}

/* ---- Task 4: Semaphore consumer ---- */
static void sem_task(void *param)
{
    (void)param;

    while (1) {
        rtos_semaphore_take(&sem, RTOS_WAIT_FOREVER);
        printf("[SemTask] Semaphore acquired! counter=%d\n", shared_counter);
        rtos_task_delay(100); /* 1 second */
    }
}

/* ---- Main ---- */
int main(void)
{
    printf("=== MiniRTOS Demo ===\n\n");

    /* Initialize subsystems */
    rtos_port_init();
    rtos_mem_init();
    rtos_scheduler_init();
    rtos_timer_service_init();

    /* Create sync primitives */
    rtos_semaphore_create(&sem, 1, 0);
    rtos_mutex_create(&mutex);
    rtos_queue_create(&queue, sizeof(uint32_t), 8, queue_buf);
    rtos_event_group_create(&events);

    /* Create heartbeat timer (periodic, every 200 ticks = 2s) */
    rtos_timer_create(&heartbeat_timer, "heartbeat",
                      RTOS_TIMER_PERIODIC, 200,
                      heartbeat_cb, NULL);
    rtos_timer_start(&heartbeat_timer);

    /* Create tasks (higher number = higher priority) */
    rtos_task_handle_t h1, h2, h3, h4;
    rtos_task_create(&h1, "producer", producer_task, NULL, 3, 0);
    rtos_task_create(&h2, "consumer", consumer_task, NULL, 4, 0);
    rtos_task_create(&h3, "worker",   worker_task,   NULL, 2, 0);
    rtos_task_create(&h4, "sem_task", sem_task,       NULL, 1, 0);

    printf("Tasks created. Starting scheduler...\n\n");

    /* Start scheduler (does not return) */
    rtos_scheduler_start();

    /* Should never reach here */
    printf("Scheduler exited!\n");
    return 0;
}
