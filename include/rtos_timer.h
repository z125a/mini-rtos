#ifndef RTOS_TIMER_H
#define RTOS_TIMER_H

#include "rtos_types.h"

typedef void (*rtos_timer_callback_t)(void *param);

typedef enum {
    RTOS_TIMER_ONE_SHOT,
    RTOS_TIMER_PERIODIC
} rtos_timer_mode_t;

typedef struct {
    char                    name[RTOS_TASK_NAME_LEN];
    rtos_timer_callback_t   callback;
    void                   *param;
    rtos_timer_mode_t       mode;
    rtos_tick_t             period;       /* Period in ticks */
    rtos_tick_t             expire_tick;  /* Next expiration tick */
    bool                    active;
    uint8_t                 id;
} rtos_timer_t;

/* Initialize the timer service (creates timer task internally) */
rtos_err_t rtos_timer_service_init(void);

/* Create a software timer */
rtos_err_t rtos_timer_create(rtos_timer_t *timer, const char *name,
                              rtos_timer_mode_t mode, rtos_tick_t period,
                              rtos_timer_callback_t callback, void *param);

/* Start a timer */
rtos_err_t rtos_timer_start(rtos_timer_t *timer);

/* Stop a timer */
rtos_err_t rtos_timer_stop(rtos_timer_t *timer);

/* Reset a timer (restart from now) */
rtos_err_t rtos_timer_reset(rtos_timer_t *timer);

/* Change timer period */
rtos_err_t rtos_timer_set_period(rtos_timer_t *timer, rtos_tick_t new_period);

/* Called from scheduler tick to process timers */
void rtos_timer_tick(void);

#endif /* RTOS_TIMER_H */
