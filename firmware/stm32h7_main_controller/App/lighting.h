/*
 * lighting.h - Light hours, and slow changes of brightness.
 */
#ifndef LIGHTING_H
#define LIGHTING_H

#include <stdbool.h>
#include <stdint.h>

#include "settings.h"

/* Is it between light_on and light_off? day_ms = milliseconds since midnight. */
bool lighting_is_day(const settings_t *s, int32_t day_ms);

/* The next brightness in %, to keep the light sensor near light_target. */
float lighting_auto(float now_pct, const settings_t *s, bool lux_ok, float lux, uint32_t dt_ms);

/* Moves from now_pct towards target_pct, no faster than pct_per_s. */
float lighting_ramp(float now_pct, float target_pct, float pct_per_s, uint32_t dt_ms);

#endif /* LIGHTING_H */
