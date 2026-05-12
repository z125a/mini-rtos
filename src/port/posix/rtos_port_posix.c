#define _GNU_SOURCE
#include "rtos_port.h"
#include "rtos_scheduler.h"

#include <pthread.h>
#include <semaphore.h>
#include <signal.h>
#include <time.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

/* ---- Port context: each RTOS task is a pthread ---- */
struct rtos_port_context {
    pthread_t       thread;
    sem_t           run_sem;    /* Posted when this task should run */
    rtos_task_func_t func;
    void            *param;
    bool             started;
};

/* Global critical section mutex */
static pthread_mutex_t critical_mutex = PTHREAD_MUTEX_INITIALIZER;
static int critical_nesting = 0;

/* Tick timer */
static timer_t tick_timer;
static volatile bool tick_running = false;

/* Tick count */
static volatile rtos_tick_t port_tick_count = 0;

/* ---- Task thread entry point ---- */
static void *task_thread_entry(void *arg)
{
    rtos_port_context_t *ctx = (rtos_port_context_t *)arg;

    /* Wait until scheduler tells us to run */
    sem_wait(&ctx->run_sem);
    ctx->started = true;

    /* Execute the task function */
    ctx->func(ctx->param);

    return NULL;
}

/* ---- Tick signal handler ---- */
static void tick_handler(int sig, siginfo_t *si, void *uc)
{
    (void)sig; (void)si; (void)uc;

    if (!tick_running) return;

    port_tick_count++;
    rtos_scheduler_tick();
}

/* ---- Port API implementation ---- */

void rtos_port_init(void)
{
    critical_nesting = 0;

    /* Set up signal handler for tick */
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_flags = SA_SIGINFO;
    sa.sa_sigaction = tick_handler;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGALRM, &sa, NULL);
}

rtos_port_context_t *rtos_port_task_create(rtos_task_func_t func, void *param,
                                            uint32_t stack_size)
{
    (void)stack_size; /* POSIX manages its own stacks */

    rtos_port_context_t *ctx = calloc(1, sizeof(rtos_port_context_t));
    if (!ctx) return NULL;

    ctx->func = func;
    ctx->param = param;
    ctx->started = false;
    sem_init(&ctx->run_sem, 0, 0);

    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);

    if (pthread_create(&ctx->thread, &attr, task_thread_entry, ctx) != 0) {
        sem_destroy(&ctx->run_sem);
        free(ctx);
        pthread_attr_destroy(&attr);
        return NULL;
    }

    pthread_attr_destroy(&attr);
    return ctx;
}

void rtos_port_task_destroy(rtos_port_context_t *ctx)
{
    if (!ctx) return;
    pthread_cancel(ctx->thread);
    sem_destroy(&ctx->run_sem);
    free(ctx);
}

void rtos_port_context_switch(rtos_port_context_t *from,
                               rtos_port_context_t *to)
{
    if (!from || !to || from == to) return;

    /* Resume the target task */
    sem_post(&to->run_sem);

    /* Suspend the current task */
    sem_wait(&from->run_sem);
}

void rtos_port_task_resume(rtos_port_context_t *ctx)
{
    if (!ctx) return;
    sem_post(&ctx->run_sem);
}

void rtos_port_task_suspend(rtos_port_context_t *ctx)
{
    if (!ctx) {
        /* Main thread: just sleep */
        pause();
        return;
    }
    sem_wait(&ctx->run_sem);
}

void rtos_port_enter_critical(void)
{
    pthread_mutex_lock(&critical_mutex);
    critical_nesting++;
}

void rtos_port_exit_critical(void)
{
    critical_nesting--;
    pthread_mutex_unlock(&critical_mutex);
}

void rtos_port_start_tick(void)
{
    tick_running = true;

    struct sigevent sev;
    memset(&sev, 0, sizeof(sev));
    sev.sigev_notify = SIGEV_SIGNAL;
    sev.sigev_signo = SIGALRM;

    timer_create(CLOCK_REALTIME, &sev, &tick_timer);

    struct itimerspec its;
    long interval_ns = 1000000000L / RTOS_TICK_RATE_HZ;
    its.it_value.tv_sec = 0;
    its.it_value.tv_nsec = interval_ns;
    its.it_interval.tv_sec = 0;
    its.it_interval.tv_nsec = interval_ns;

    timer_settime(tick_timer, 0, &its, NULL);
}

void rtos_port_stop_tick(void)
{
    tick_running = false;

    struct itimerspec its;
    memset(&its, 0, sizeof(its));
    timer_settime(tick_timer, 0, &its, NULL);
    timer_delete(tick_timer);
}

rtos_tick_t rtos_port_get_tick(void)
{
    return port_tick_count;
}
