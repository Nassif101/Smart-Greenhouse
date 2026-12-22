/*
 * test_settings.c - Default values, limits, and settings that depend on each other.
 */
#include "settings.h"
#include "test.h"

/* Starting from the defaults, min and max are accepted and one step further is not. */
static void check_limits(const char *name, int32_t min, int32_t max)
{
    settings_t s;
    settings_defaults(&s);
    CHECK_STR(settings_set(&s, name, min - 1), "out_of_range");
    CHECK_STR(settings_set(&s, name, max + 1), "out_of_range");
    CHECK_STR(settings_set(&s, name, min), NULL);
    CHECK_STR(settings_set(&s, name, max), NULL);
}

int main(void)
{
    settings_t s;
    settings_defaults(&s);
    CHECK(settings_valid(&s));
    CHECK(s.soil_dry == 35 && s.soil_wet == 55 && s.pulse_s == 2 && s.soak_s == 600);
    CHECK(s.pump_daily_s == 60 && s.light_on == 360 && s.light_off == 1320 && s.light_target == 8000);
    CHECK(s.light_fallback == 70 && s.fan_on_temp == 26 && s.fan_full_temp == 32);
    CHECK(s.fan_min == 30 && s.humidity_max == 80 && s.soil_raw_dry == 0 && s.soil_raw_wet == 0);

    CHECK(settings_set(&s, "soil_dry", 40) == NULL && s.soil_dry == 40);
    CHECK_STR(settings_set(&s, "soil_dry", 51), "out_of_range");      /* needs 5 below wet */
    CHECK(s.soil_dry == 40);                                          /* unchanged */
    CHECK_STR(settings_set(&s, "fan_on_temp", 32), "out_of_range");   /* needs 1 below full */
    CHECK_STR(settings_set(&s, "pulse_s", 11), "out_of_range");
    CHECK_STR(settings_set(&s, "soil_dry", INT32_MAX), "out_of_range");
    CHECK_STR(settings_set(&s, "nonsense", 1), "unknown_target");

    for (int i = 0; i < SETTING_COUNT; i++) {
        CHECK(settings_set(&s, settings_name(i), settings_get(&s, i)) == NULL);
    }

    /* In these, another setting sets one of the limits. */
    check_limits("pump_daily_s", 7, 600);       /* more than three pulses of 2 s */
    check_limits("soil_dry", 0, 50);
    check_limits("soil_wet", 40, 100);
    check_limits("fan_on_temp", 10, 31);
    check_limits("fan_full_temp", 27, 45);

    /* With the other setting moved away, their own limits are reached too. */
    settings_defaults(&s);
    CHECK(settings_set(&s, "soil_wet", 100) == NULL && settings_set(&s, "soil_dry", 95) == NULL);
    CHECK(settings_set(&s, "soil_dry", 0) == NULL && settings_set(&s, "soil_wet", 5) == NULL);
    CHECK(settings_set(&s, "fan_full_temp", 45) == NULL && settings_set(&s, "fan_on_temp", 44) == NULL);
    CHECK(settings_set(&s, "fan_on_temp", 10) == NULL && settings_set(&s, "fan_full_temp", 11) == NULL);

    settings_defaults(&s);
    CHECK(settings_set(&s, "pulse_s", 1) == NULL && settings_set(&s, "pump_daily_s", 5) == NULL);
    CHECK_STR(settings_set(&s, "pulse_s", 2), "out_of_range");

    check_limits("soil_raw_dry", 0, 65535);
    check_limits("soil_raw_wet", 0, 65535);
    check_limits("pulse_s", 1, 10);
    check_limits("soak_s", 60, 3600);
    check_limits("light_on", 0, 1439);
    check_limits("light_off", 0, 1439);
    check_limits("light_target", 0, 50000);
    check_limits("light_fallback", 0, 100);
    check_limits("fan_min", 20, 100);
    check_limits("humidity_max", 30, 100);

    /* Settings read from flash are checked as a whole. */
    settings_defaults(&s);
    s.soil_wet = s.soil_dry;
    CHECK(!settings_valid(&s));
    settings_defaults(&s);
    s.pulse_s = 0;
    CHECK(!settings_valid(&s));

    TEST_END();
}
