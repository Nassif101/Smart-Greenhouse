/*
 * settings.c - One table describes every setting; the functions only walk through it.
 */
#include "settings.h"

#include <stddef.h>
#include <string.h>

typedef struct {
    const char *name;
    size_t offset;      /* where the value is inside settings_t, in bytes */
    int32_t initial;
    int32_t min;
    int32_t max;
} setting_info_t;

/* #field turns the field into text, so the name always matches settings_t. */
#define SETTING(field, initial, min, max) {#field, offsetof(settings_t, field), initial, min, max}

static const setting_info_t table[] = {
    /*      name            default   min    max */
    SETTING(soil_dry,            35,    0,   100),
    SETTING(soil_wet,            55,    0,   100),
    SETTING(soil_raw_dry,         0,    0, 65535),
    SETTING(soil_raw_wet,         0,    0, 65535),
    SETTING(pulse_s,              2,    1,    10),
    SETTING(soak_s,             600,   60,  3600),
    SETTING(pump_daily_s,        60,    5,   600),
    SETTING(light_on,        6 * 60,    0,  1439),
    SETTING(light_off,      22 * 60,    0,  1439),
    SETTING(light_target,      8000,    0, 50000),
    SETTING(light_fallback,      70,    0,   100),
    SETTING(fan_on_temp,         26,   10,    45),
    SETTING(fan_full_temp,       32,   10,    45),
    SETTING(fan_min,             30,   20,   100),
    SETTING(humidity_max,        80,   30,   100),
};

_Static_assert(sizeof table / sizeof table[0] == SETTING_COUNT, "one row per setting");
_Static_assert(sizeof(settings_t) == SETTING_COUNT * sizeof(int32_t), "one field per setting");

/* The address of setting i inside s. */
static int32_t *field(settings_t *s, int i)
{
    return (int32_t *)((char *)s + table[i].offset);
}

const char *settings_name(int i)
{
    return table[i].name;
}

int32_t settings_get(const settings_t *s, int i)
{
    return *(const int32_t *)((const char *)s + table[i].offset);
}

void settings_defaults(settings_t *s)
{
    for (int i = 0; i < SETTING_COUNT; i++) {
        *field(s, i) = table[i].initial;
    }
}

bool settings_valid(const settings_t *s)
{
    for (int i = 0; i < SETTING_COUNT; i++) {
        int32_t value = settings_get(s, i);
        if (value < table[i].min || value > table[i].max) {
            return false;
        }
    }
    /* 1. The gap stops the pump from starting again at once.
     * 2. cooling.c divides by this gap, so it must not be zero.
     * 3. If the daily limit ended every third pulse, watering could never check
     *    whether it has any effect. */
    return s->soil_dry + 5 <= s->soil_wet &&
           s->fan_on_temp + 1 <= s->fan_full_temp &&
           s->pump_daily_s > CHECK_PULSES * s->pulse_s;
}

const char *settings_set(settings_t *s, const char *name, int32_t value)
{
    for (int i = 0; i < SETTING_COUNT; i++) {
        if (strcmp(name, table[i].name) == 0) {
            settings_t changed = *s;        /* try it on a copy first */
            *field(&changed, i) = value;
            if (!settings_valid(&changed)) {
                return "out_of_range";
            }
            *s = changed;
            return NULL;
        }
    }
    return "unknown_target";
}
