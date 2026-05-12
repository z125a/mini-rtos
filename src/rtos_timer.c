#include "rtos_timer.h"
#include "rtos_port.h"
#include <string.h>
#include <stdio.h>

static rtos_timer_t *timer_list[RTOS_MAX_TIMERS];
static uint32_t timer_count = 0;
static rtos_tick_t current_tick = 0;

rtos_err_t rtos_timer_service_init(void)
{
    memset(timer_list, 0, sizeof(timer_list));
    timer_count = 0;
    return RTOS_OK;
}

rtos_err_t rtos_timer_create(rtos_timer_t *timer, const char *name,
                              rtos_timer_mode_t mode, rtos_tick_t period,
                              rtos_timer_callback_t callback, void *param)
{
    if (!timer || !callback || period == 0) {
        return RTOS_ERR_INVALID_PARAM;
    }
    if (timer_count >= RTOS_MAX_TIMERS) {
        return RTOS_ERR_NO_MEMORY;
    }

    if (name) {
        strncpy(timer->name, name, RTOS_TASK_NAME_LEN - 1);
        timer->name[RTOS_TASK_NAME_LEN - 1] = '\0';
    }
    timer->callback = callback;
    timer->param = param;
    timer->mode = mode;
    timer->period = period;
    timer->expire_tick = 0;
    timer->active = false;
    timer->id = (uint8_t)timer_count;

    timer_list[timer_count] = timer;
    timer_count++;

    return RTOS_OK;
}

rtos_err_t rtos_timer_start(rtos_timer_t *timer)
{
    if (!timer) return RTOS_ERR_INVALID_PARAM;

    rtos_port_enter_critical();
    timer->expire_tick = current_tick + timer->period;
    timer->active = true;
    rtos_port_exit_critical();

    return RTOS_OK;
}

rtos_err_t rtos_timer_stop(rtos_timer_t *timer)
{
    if (!timer) return RTOS_ERR_INVALID_PARAM;

    rtos_port_enter_critical();
    timer->active = false;
    rtos_port_exit_critical();

    return RTOS_OK;
}

rtos_err_t rtos_timer_reset(rtos_timer_t *timer)
{
    if (!timer) return RTOS_ERR_INVALID_PARAM;

    rtos_port_enter_critical();
    timer->expire_tick = current_tick + timer->period;
    timer->active = true;
    rtos_port_exit_critical();

    return RTOS_OK;
}

rtos_err_t rtos_timer_set_period(rtos_timer_t *timer, rtos_tick_t new_period)
{
    if (!timer || new_period == 0) return RTOS_ERR_INVALID_PARAM;

    rtos_port_enter_critical();
    timer->period = new_period;
    if (timer->active) {
        timer->expire_tick = current_tick + new_period;
    }
    rtos_port_exit_critical();

    return RTOS_OK;
}

void rtos_timer_tick(void)
{
    current_tick++;

    for (uint32_t i = 0; i < timer_count; i++) {
        rtos_timer_t *timer = timer_list[i];
        if (!timer || !timer->active) continue;

        if (current_tick >= timer->expire_tick) {
            /* Fire callback */
            timer->callback(timer->param);

            if (timer->mode == RTOS_TIMER_PERIODIC) {
                timer->expire_tick = current_tick + timer->period;
            } else {
                timer->active = false;
            }
        }
    }
}
