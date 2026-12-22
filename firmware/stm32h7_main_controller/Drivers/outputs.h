/*
 * outputs.h - The four things the greenhouse can switch: 2 LED strips, fan, pump.
 */
#ifndef OUTPUTS_H
#define OUTPUTS_H

#include <stdbool.h>
#include <stdint.h>

void outputs_init(void);                       /* everything starts off */
void outputs_led(int channel, float percent);  /* channel 0 or 1 */
void outputs_fan(float percent);
void outputs_pump(bool on);
void outputs_all_off(void);

/* How many of the timer's `period` counts the signal is on.
 * Written so that "not a number" ends up as 0 (off). */
static inline uint32_t pwm_compare(float percent, uint32_t period)
{
    if (!(percent > 0.0f)) {
        return 0U;
    }
    if (percent >= 100.0f) {
        return period;
    }
    return (uint32_t)(percent * (float)period / 100.0f + 0.5f);
}

#endif /* OUTPUTS_H */
