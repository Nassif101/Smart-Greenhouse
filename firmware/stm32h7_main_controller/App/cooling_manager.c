/*
 * cooling_manager.c - Fan PWM speed manager stub.
 */
#include "cooling_manager.h"

static uint8_t s_fan_percent = 0U;

void cooling_manager_init(void)
{
    s_fan_percent = 0U;
}

void cooling_manager_update_auto(uint32_t now_ms)
{
    (void)now_ms;
    /* TODO: SHT41 air temperature/humidity hysteresis -> fan MOSFET PWM. */
}

void cooling_manager_set_speed(uint8_t percent)
{
    s_fan_percent = (percent > 100U) ? 100U : percent;
}

uint8_t cooling_manager_get_speed(void)
{
    return s_fan_percent;
}

void cooling_manager_force_off(void)
{
    s_fan_percent = 0U;
}
