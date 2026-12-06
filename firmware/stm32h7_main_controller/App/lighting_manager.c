/*
 * lighting_manager.c - LED strip dimming manager stub.
 */
#include "lighting_manager.h"

static uint8_t s_brightness[GH_LED_CHANNEL_COUNT] = {0U, 0U};

void lighting_manager_init(void)
{
    s_brightness[0] = 0U;
    s_brightness[1] = 0U;
}

void lighting_manager_update_auto(uint32_t now_ms)
{
    (void)now_ms;
    /* TODO: schedule + VEML7700 lux feedback -> LM3429 PWM duty cycle. */
}

void lighting_manager_set_brightness(uint8_t channel, uint8_t percent)
{
    if (channel >= GH_LED_CHANNEL_COUNT) {
        return;
    }
    s_brightness[channel] = (percent > 100U) ? 100U : percent;
}

uint8_t lighting_manager_get_brightness(uint8_t channel)
{
    return (channel < GH_LED_CHANNEL_COUNT) ? s_brightness[channel] : 0U;
}

void lighting_manager_force_off(void)
{
    s_brightness[0] = 0U;
    s_brightness[1] = 0U;
}
