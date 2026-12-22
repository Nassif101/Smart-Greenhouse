/*
 * test_rules.c - When to water, how bright the lights are, how fast the fan runs.
 */
#include "cooling.h"
#include "lighting.h"
#include "settings.h"
#include "test.h"
#include "watering.h"

#define STEP_MS 20
#define AT(h, m) (((h) * 60 + (m)) * 60000)     /* time of day in milliseconds */

static settings_t s;
static watering_t w;

/* Lets time pass with this soil moisture. Returns how long the pump was on. */
static int water(int ms, float soil_pct)
{
    int on_ms = 0;
    for (int t = 0; t < ms; t += STEP_MS) {
        if (watering_step(&w, &s, soil_pct, true, STEP_MS)) {
            on_ms += STEP_MS;
        }
    }
    return on_ms;
}

static void test_watering(void)
{
    w = (watering_t){0};
    CHECK(water(3600000, 40) == 0);                 /* above soil_dry: nothing */
    CHECK(water(2000, 30) == 2000);                 /* first pulse */
    CHECK(water(599000, 30) == 0);                  /* soaking */
    CHECK(water(4000, 50) == 2000);                 /* not yet at soil_wet: next pulse */
    CHECK(water(1300000, 56) == 0 && w.phase == WATER_IDLE);
    CHECK(water(1300000, 50) == 0);                 /* between dry and wet: does not start */

    w = (watering_t){0};
    CHECK(water(2000, 34) == 2000);
    CHECK(water(1300000, 55) == 0 && w.phase == WATER_IDLE);    /* exactly soil_wet is enough */
}

static void test_watering_without_effect(void)
{
    w = (watering_t){0};
    CHECK(water(1900000, 30) == 6000 && w.ineffective);         /* three pulses, then stops */
    CHECK(water(3600000, 30) == 0);                             /* and stays stopped */
    w.ineffective = false;
    CHECK(water(2000, 30) == 2000);                             /* cleared: tries again */

    /* 2 points in three pulses is enough. The next three are measured from there. */
    w = (watering_t){0};
    CHECK(water(1700000, 30) == 6000);
    CHECK(water(200000, 32) == 2000 && !w.ineffective);
    CHECK(water(1800000, 33) == 4000 && w.ineffective);

    /* Reaching soil_wet is a success, however small the last gain was. */
    w = (watering_t){0};
    CHECK(water(1700000, 30) == 6000);
    CHECK(water(1800000, 54) == 6000);
    CHECK(water(300000, 55) == 0 && !w.ineffective && w.phase == WATER_IDLE);
}

static void test_watering_interrupted(void)
{
    /* Stopped during a pulse: the pump goes off and the soak starts. */
    w = (watering_t){0};
    CHECK(water(1000, 30) == 1000);
    CHECK(!watering_step(&w, &s, 30, false, STEP_MS) && w.phase == WATER_SOAK);
    CHECK(water(599000, 30) == 0);
    CHECK(water(3000, 30) == 2000);

    /* Still not allowed when the soak ends: this watering is over. */
    w = (watering_t){0};
    CHECK(water(1000, 30) == 1000);
    for (int t = 0; t < 700000; t += STEP_MS) {
        CHECK(!watering_step(&w, &s, 30, false, STEP_MS));
    }
    CHECK(w.phase == WATER_IDLE);
    CHECK(water(10000, 50) == 0);

    /* A soak after a manual run or a restart: 50 % is not dry, so nothing starts. */
    w = (watering_t){0};
    watering_stop(&w, &s);
    CHECK(water(1300000, 50) == 0);
    watering_stop(&w, &s);
    CHECK(water(599000, 30) == 0 && water(3000, 30) == 2000);
}

static void test_lighting(void)
{
    CHECK(!lighting_is_day(&s, AT(5, 59)) && lighting_is_day(&s, AT(6, 0)));
    CHECK(lighting_is_day(&s, AT(21, 59)) && !lighting_is_day(&s, AT(22, 0)));

    settings_t night = s;
    night.light_on = 20 * 60;
    night.light_off = 8 * 60;
    CHECK(lighting_is_day(&night, AT(23, 0)) && lighting_is_day(&night, AT(7, 59)));
    CHECK(lighting_is_day(&night, AT(20, 0)) && !lighting_is_day(&night, AT(8, 0)));
    CHECK(!lighting_is_day(&night, AT(12, 0)));
    night.light_off = night.light_on;
    CHECK(!lighting_is_day(&night, AT(20, 0)));     /* same time: never */

    CHECK_NEAR(lighting_auto(50, &s, true, 5000, 1000), 51, 0.01f);
    CHECK_NEAR(lighting_auto(50, &s, true, 7100, 1000), 51, 0.01f);
    CHECK_NEAR(lighting_auto(50, &s, true, 7300, 1000), 50, 0.01f);     /* within 10 % */
    CHECK_NEAR(lighting_auto(50, &s, true, 8500, 1000), 50, 0.01f);
    CHECK_NEAR(lighting_auto(50, &s, true, 9000, 1000), 49, 0.01f);
    CHECK_NEAR(lighting_auto(50, &s, false, 0, 1000), 51, 0.01f);       /* towards light_fallback */
    CHECK_NEAR(lighting_auto(90, &s, false, 0, 1000), 89, 0.01f);
    CHECK(lighting_auto(100, &s, true, 0, 1000) == 100);
    CHECK(lighting_auto(0, &s, true, 50000, 1000) == 0);

    CHECK_NEAR(lighting_ramp(0, 60, 12, 1000), 12, 0.01f);
    CHECK_NEAR(lighting_ramp(60, 0, 12, 1000), 48, 0.01f);
    CHECK(lighting_ramp(59, 60, 12, 1000) == 60);   /* does not overshoot */
    CHECK(lighting_ramp(1, 0, 12, 1000) == 0);
}

static void test_cooling(void)
{
    cooling_t c = {0};
    CHECK(cooling_auto(&c, &s, 25.9f, 50) == 0);
    CHECK_NEAR(cooling_auto(&c, &s, 26, 50), 30, 0.1f);
    CHECK_NEAR(cooling_auto(&c, &s, 29, 50), 65, 0.1f);
    CHECK(cooling_auto(&c, &s, 40, 50) == 100);
    CHECK_NEAR(cooling_auto(&c, &s, 25.5f, 50), 30, 0.1f);  /* stays on until 1 C below */
    CHECK_NEAR(cooling_auto(&c, &s, 25.1f, 50), 30, 0.1f);
    CHECK(cooling_auto(&c, &s, 25, 50) == 0);
    CHECK(cooling_auto(&c, &s, 25.5f, 50) == 0);            /* and off until fan_on_temp */

    CHECK(cooling_auto(&c, &s, 20, 80) == 0);
    CHECK(cooling_auto(&c, &s, 20, 81) == 40 && cooling_auto(&c, &s, 20, 76) == 40);
    CHECK(cooling_auto(&c, &s, 20, 75) == 0);
    CHECK_NEAR(cooling_auto(&c, &s, 29, 90), 65, 0.1f);     /* the higher demand wins */

    settings_t slow = s;
    slow.fan_min = 60;                                      /* this fan does not turn at 40 % */
    c = (cooling_t){0};
    CHECK(cooling_auto(&c, &slow, 20, 90) == 60);

    c = (cooling_t){0};
    for (int t = 0; t < 1000; t += STEP_MS) {
        CHECK(cooling_kick(&c, 30, STEP_MS) == 100);        /* starting */
    }
    CHECK(cooling_kick(&c, 30, STEP_MS) == 30);
    CHECK(cooling_kick(&c, 50, STEP_MS) == 50);             /* already turning: no kick */
    CHECK(cooling_kick(&c, 0, STEP_MS) == 0 && cooling_kick(&c, 30, STEP_MS) == 100);
}

/* Other settings and another step length: no number may be built into the code. */
static void test_other_values(void)
{
    settings_t other = s;
    other.pulse_s = 4;
    other.soak_s = 120;
    other.light_fallback = 20;

    int on_ms = 0;
    w = (watering_t){0};
    for (int t = 0; t < 4000 + 120000; t += 100) {
        on_ms += watering_step(&w, &other, 30, true, 100) ? 100 : 0;
    }
    CHECK(on_ms == 4000);
    CHECK(watering_step(&w, &other, 30, true, 100));        /* the next pulse */

    CHECK_NEAR(lighting_auto(50, &other, false, 0, 1000), 49, 0.01f);
    float pct = 50;
    for (int t = 0; t < 1000; t += STEP_MS) {
        pct = lighting_auto(pct, &s, true, 0, STEP_MS);
    }
    CHECK_NEAR(pct, 51, 0.01f);

    cooling_t c = {0};
    for (int t = 0; t < 1000; t += 100) {
        CHECK(cooling_kick(&c, 30, 100) == 100);
    }
    CHECK(cooling_kick(&c, 30, 100) == 30);
}

int main(void)
{
    settings_defaults(&s);
    test_watering();
    test_watering_without_effect();
    test_watering_interrupted();
    test_lighting();
    test_cooling();
    test_other_values();
    TEST_END();
}
