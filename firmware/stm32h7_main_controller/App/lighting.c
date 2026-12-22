/*
 * lighting.c - The lights change slowly on purpose. The light sensor also sees our
 * own lights, so a fast change would overshoot and start to flicker.
 */
#include "lighting.h"

#define AUTO_PCT_PER_S  1.0f
#define BAND            0.1f    /* within 10 % of the target is good enough */

bool lighting_is_day(const settings_t *s, int32_t day_ms)
{
    int32_t minute = day_ms / 60000;
    if (s->light_on <= s->light_off) {
        return minute >= s->light_on && minute < s->light_off;
    }
    return minute >= s->light_on || minute < s->light_off;      /* across midnight */
}

float lighting_ramp(float now_pct, float target_pct, float pct_per_s, uint32_t dt_ms)
{
    float step = pct_per_s * (float)dt_ms / 1000.0f;
    if (now_pct < target_pct - step) {
        return now_pct + step;
    }
    if (now_pct > target_pct + step) {
        return now_pct - step;
    }
    return target_pct;
}

float lighting_auto(float now_pct, const settings_t *s, bool lux_ok, float lux, uint32_t dt_ms)
{
    float wanted_lux = (float)s->light_target;
    float target_pct = now_pct;         /* stay, unless one of these applies */

    if (!lux_ok) {
        target_pct = (float)s->light_fallback;
    } else if (lux < wanted_lux * (1.0f - BAND)) {
        target_pct = 100.0f;
    } else if (lux > wanted_lux * (1.0f + BAND)) {
        target_pct = 0.0f;
    }
    return lighting_ramp(now_pct, target_pct, AUTO_PCT_PER_S, dt_ms);
}
