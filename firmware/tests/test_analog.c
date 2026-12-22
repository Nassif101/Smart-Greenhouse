/*
 * test_analog.c - Raw soil sensor value to percent, and when not to believe it.
 */
#include "analog.h"
#include "test.h"

int main(void)
{
    float p = -1.0f;

    /* Calibrated: 50000 in dry soil, 25000 in wet soil. */
    CHECK(analog_soil_percent(50000, 50000, 25000, &p) && p == 0.0f);
    CHECK(analog_soil_percent(25000, 50000, 25000, &p) && p == 100.0f);
    CHECK(analog_soil_percent(37500, 50000, 25000, &p));
    CHECK_NEAR(p, 50.0f, 0.01f);

    /* Drier or wetter than the calibration points: stay within 0..100. */
    CHECK(analog_soil_percent(52000, 50000, 25000, &p) && p == 0.0f);
    CHECK(analog_soil_percent(20000, 50000, 25000, &p) && p == 100.0f);

    /* The edges of the believable range. */
    CHECK(analog_soil_percent(6000, 50000, 25000, &p));
    CHECK(!analog_soil_percent(5999, 50000, 25000, &p));
    CHECK(analog_soil_percent(61500, 50000, 25000, &p));
    CHECK(!analog_soil_percent(61501, 50000, 25000, &p));

    CHECK(!analog_soil_percent(100, 50000, 25000, &p));     /* unplugged */
    CHECK(!analog_soil_percent(65000, 50000, 25000, &p));   /* shorted to supply */
    CHECK(!analog_soil_percent(37500, 0, 0, &p));           /* not calibrated */
    CHECK(!analog_soil_percent(45000, 45000, 0, &p));       /* only the dry value saved so far */
    CHECK(!analog_soil_percent(37500, 38499, 37500, &p));   /* points too close */
    CHECK(analog_soil_percent(37500, 38500, 37500, &p));    /* just far enough apart */
    CHECK(!analog_soil_percent(37500, 25000, 50000, &p));   /* entered the wrong way round */

    TEST_END();
}
