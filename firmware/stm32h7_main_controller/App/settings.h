/*
 * settings.h - Everything the owner can change from the dashboard.
 *
 * All values are whole numbers of the same type. That lets one table in
 * settings.c hold the name, default and limits of every setting.
 */
#ifndef SETTINGS_H
#define SETTINGS_H

#include <stdbool.h>
#include <stdint.h>

#define SETTING_COUNT 15
#define CHECK_PULSES  3     /* watering checks its effect after this many pulses */

typedef struct {
    int32_t soil_dry;         /* %, start watering below this */
    int32_t soil_wet;         /* %, stop watering once this is reached */
    int32_t soil_raw_dry;     /* ADC value in dry soil, 0 = not calibrated */
    int32_t soil_raw_wet;     /* ADC value in wet soil, 0 = not calibrated */
    int32_t pulse_s;          /* length of one watering pulse */
    int32_t soak_s;           /* wait after a pulse, so the water can spread */
    int32_t pump_daily_s;     /* most pump time per day, more than CHECK_PULSES pulses */
    int32_t light_on;         /* minutes after midnight */
    int32_t light_off;
    int32_t light_target;     /* lux */
    int32_t light_fallback;   /* %, used when the light sensor fails */
    int32_t fan_on_temp;      /* C, fan starts */
    int32_t fan_full_temp;    /* C, fan at 100 % */
    int32_t fan_min;          /* %, slowest speed at which the fan still turns */
    int32_t humidity_max;     /* %, fan starts above this */
} settings_t;

void settings_defaults(settings_t *s);
bool settings_valid(const settings_t *s);

/* Changes one setting. Returns NULL if accepted, otherwise the reason. */
const char *settings_set(settings_t *s, const char *name, int32_t value);

/* For going through all settings: i is 0 to SETTING_COUNT - 1. */
const char *settings_name(int i);
int32_t settings_get(const settings_t *s, int i);

#endif /* SETTINGS_H */
