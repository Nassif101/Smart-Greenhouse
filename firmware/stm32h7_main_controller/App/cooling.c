/*
 * cooling.c - See cooling.h for the curve.
 */
#include "cooling.h"

#include <math.h>

#define TEMP_GAP_C       1.0f   /* switch off this far below the switch-on point */
#define HUMIDITY_GAP     5.0f
#define HUMIDITY_FAN_PCT 40.0f
#define KICK_MS          1000U

float cooling_auto(cooling_t *c, const settings_t *s, float temp_c, float humidity_pct)
{
    float on = (float)s->fan_on_temp;
    float full = (float)s->fan_full_temp;
    float min = (float)s->fan_min;
    float humidity_max = (float)s->humidity_max;

    /* Between the two limits nothing changes: a fan that runs keeps running. */
    if (temp_c >= on) {
        c->temp_on = true;
    } else if (temp_c <= on - TEMP_GAP_C) {
        c->temp_on = false;
    }
    if (humidity_pct > humidity_max) {
        c->humid_on = true;
    } else if (humidity_pct <= humidity_max - HUMIDITY_GAP) {
        c->humid_on = false;
    }

    float pct = 0.0f;
    if (c->temp_on) {
        pct = min + (100.0f - min) * (temp_c - on) / (full - on);
        pct = fminf(fmaxf(pct, min), 100.0f);
    }
    if (c->humid_on) {
        pct = fmaxf(pct, fmaxf(HUMIDITY_FAN_PCT, min));
    }
    return pct;
}

float cooling_kick(cooling_t *c, float wanted_pct, uint32_t dt_ms)
{
    if (wanted_pct <= 0.0f) {
        c->running = false;
        return 0.0f;
    }
    if (!c->running) {
        c->running = true;
        c->kick_ms = KICK_MS;
    } else {
        c->kick_ms = (c->kick_ms > dt_ms) ? c->kick_ms - dt_ms : 0U;
    }
    return (c->kick_ms > 0U) ? 100.0f : wanted_pct;
}
