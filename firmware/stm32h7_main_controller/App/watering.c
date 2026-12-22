/*
 * watering.c - See watering.h for the diagram.
 */
#include "watering.h"

#define CHECK_PULSES  3         /* after this many pulses ... */
#define MIN_GAIN_PCT  2.0f      /* ... the soil must be at least this much wetter */

void watering_stop(watering_t *w, const settings_t *s)
{
    w->phase = WATER_SOAK;
    w->left_ms = (uint32_t)s->soak_s * 1000U;
}

bool watering_step(watering_t *w, const settings_t *s, float soil_pct, bool allowed,
                   uint32_t dt_ms)
{
    w->left_ms = (w->left_ms > dt_ms) ? w->left_ms - dt_ms : 0U;

    if (w->phase == WATER_PULSE) {
        if (allowed && w->left_ms > 0U) {
            return true;
        }
        watering_stop(w, s);
    }
    if (w->phase == WATER_SOAK && w->left_ms > 0U) {
        return false;
    }

    /* Idle, or a soak has just ended. Is a pulse needed? Once started, we water
     * until soil_wet. Without earlier pulses (idle, or a soak after a manual run
     * or a restart) we start only below soil_dry. */
    int32_t goal = (w->pulses > 0) ? s->soil_wet : s->soil_dry;
    bool needed = allowed && !w->ineffective && soil_pct < (float)goal;

    if (needed && w->pulses == CHECK_PULSES) {
        w->ineffective = soil_pct - w->start_pct < MIN_GAIN_PCT;
        needed = !w->ineffective;
        w->pulses = 0;          /* measure the next pulses from here */
    }
    if (!needed) {
        w->phase = WATER_IDLE;
        w->pulses = 0;
        return false;
    }

    if (w->pulses == 0) {
        w->start_pct = soil_pct;
    }
    w->pulses++;
    w->phase = WATER_PULSE;
    w->left_ms = (uint32_t)s->pulse_s * 1000U;
    return true;
}
