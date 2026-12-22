/*
 * analog.h - Soil moisture, pump current and the float switch.
 *
 * Call these from one task only: both analog inputs share ADC1.
 */
#ifndef ANALOG_H
#define ANALOG_H

#include <stdbool.h>
#include <stdint.h>

void     analog_init(void);
uint16_t analog_soil_raw(void);       /* 0..65535 = 0..3.3 V; 0 if the ADC fails */
float    analog_pump_amps(void);      /* 0 if no sensor is fitted, 99 if the ADC fails */
bool     analog_water_present(void);  /* float switch closed */

/* A real sensor stays between about 0.3 V and 3.1 V. Outside that range it is
 * unplugged (pulled to ground) or shorted. Dry soil reads higher than wet. */
#define SOIL_RAW_MIN        6000
#define SOIL_RAW_MAX        61500
#define SOIL_MIN_CAL_SPAN   1000

/* Converts a raw reading using the values measured in dry and in wet soil.
 * Returns false if the reading or the calibration cannot be trusted. */
static inline bool analog_soil_percent(uint16_t raw, int32_t raw_dry, int32_t raw_wet,
                                       float *percent)
{
    int32_t span = raw_dry - raw_wet;
    if (raw < SOIL_RAW_MIN || raw > SOIL_RAW_MAX ||
        raw_wet < SOIL_RAW_MIN || span < SOIL_MIN_CAL_SPAN) {
        return false;
    }
    float p = 100.0f * (float)(raw_dry - (int32_t)raw) / (float)span;
    *percent = (p < 0.0f) ? 0.0f : (p > 100.0f) ? 100.0f : p;
    return true;
}

#endif /* ANALOG_H */
