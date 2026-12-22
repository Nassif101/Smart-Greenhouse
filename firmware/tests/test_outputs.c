/*
 * test_outputs.c - Percent to PWM compare value.
 */
#include "outputs.h"
#include "test.h"

int main(void)
{
    CHECK(pwm_compare(0.0f, 1000) == 0);
    CHECK(pwm_compare(50.0f, 1000) == 500);
    CHECK(pwm_compare(100.0f, 1000) == 1000);

    /* Anything outside 0..100, or not a number, must still be safe. */
    CHECK(pwm_compare(120.0f, 1000) == 1000);
    CHECK(pwm_compare(-5.0f, 1000) == 0);
    CHECK(pwm_compare(NAN, 1000) == 0);

    TEST_END();
}
