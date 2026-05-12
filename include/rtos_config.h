#ifndef RTOS_CONFIG_H
#define RTOS_CONFIG_H

/* Maximum number of tasks */
#define RTOS_MAX_TASKS          16

/* Priority levels (0 = lowest, RTOS_MAX_PRIORITIES-1 = highest) */
#define RTOS_MAX_PRIORITIES     8

/* System tick frequency in Hz */
#define RTOS_TICK_RATE_HZ       100

/* Time slice for round-robin among same-priority tasks (in ticks) */
#define RTOS_TIME_SLICE_TICKS   10

/* Default stack size per task (bytes, used by port layer) */
#define RTOS_DEFAULT_STACK_SIZE 4096

/* Heap size for rtos_mem allocator */
#define RTOS_HEAP_SIZE          (64 * 1024)

/* Maximum number of software timers */
#define RTOS_MAX_TIMERS         8

/* Timer service task priority (should be high) */
#define RTOS_TIMER_TASK_PRIORITY (RTOS_MAX_PRIORITIES - 1)

/* Idle task priority (always 0) */
#define RTOS_IDLE_TASK_PRIORITY 0

/* Task name max length */
#define RTOS_TASK_NAME_LEN      16

#endif /* RTOS_CONFIG_H */
