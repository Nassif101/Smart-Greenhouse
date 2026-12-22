/*
 * watering.h - Waters in short pulses, with a pause after each one.
 *
 * Water needs minutes to spread through soil. Pumping until the sensor reads
 * "wet" would therefore pump far too much.
 *
 *            below soil_dry       pulse_s over, or not allowed
 *     IDLE -----------------> PULSE ----------------------------> SOAK
 *       ^                       ^                                  |
 *       |                       |         still below soil_wet     |
 *       |                       +----------------------------------+
 *       +----------------------------------------------------------+
 *                soil_wet reached, not allowed, or no effect
 */
#ifndef WATERING_H
#define WATERING_H

#include <stdbool.h>
#include <stdint.h>

#include "settings.h"

typedef enum { WATER_IDLE, WATER_PULSE, WATER_SOAK } water_phase_t;

typedef struct {
    water_phase_t phase;
    uint32_t left_ms;       /* time left in this pulse or soak */
    int pulses;             /* since start_pct was measured */
    float start_pct;        /* soil moisture before those pulses */
    bool ineffective;       /* watered, but the soil did not get wetter: stopped */
} watering_t;

/* Call this regularly. dt_ms is the time since the last call. True = pump on.
 * allowed = false ends a pulse at once. The soak keeps counting. */
bool watering_step(watering_t *w, const settings_t *s, float soil_pct, bool allowed,
                   uint32_t dt_ms);

/* Ends a pulse now and starts the soak. Call it only when the pump was running:
 * every call starts a full soak. */
void watering_stop(watering_t *w, const settings_t *s);

#endif /* WATERING_H */
