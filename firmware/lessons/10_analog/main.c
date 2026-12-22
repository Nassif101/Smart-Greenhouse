/*
 * Lesson 10: Soil sensor, pump current and float switch
 *
 * Goal:
 *   See the raw values that the control rules will work with.
 *       tio -b 115200 /dev/cu.usbmodem*
 *
 * Wiring:
 *   Soil sensor output -> PA3, with about 100 kOhm from PA3 to ground.
 *   Without that resistor an unplugged sensor gives random values.
 *   Float switch between PE4 and ground.
 *   Never put more than 3.3 V on an analog pin.
 *
 * Calibration:
 *   Write down "raw" with the sensor in dry soil and again in wet soil. These
 *   become the settings soil_raw_dry and soil_raw_wet.
 */
#include <stdio.h>

#include "analog.h"
#include "board_clock.h"
#include "board_pins.h"
#include "board_time.h"
#include "board_uart.h"

int main(void)
{
    board_clock_init_400mhz();
    board_time_init();
    board_uart_init(115200U);
    analog_init();

    printf("\n=== Lesson 10: analog inputs and float switch ===\n");
    printf("Pump current sensor: %s\n", PUMP_CURRENT_FITTED ? "fitted" : "not fitted, reads 0");

    for (;;) {
        /* Printed as whole mV and mA: this C library leaves out %f to save space. */
        unsigned raw = analog_soil_raw();
        printf("soil raw %5u = %4u mV   pump %d mA   water: %s\n",
               raw, raw * 3300U / 65535U,
               (int)(analog_pump_amps() * 1000.0f),
               analog_water_present() ? "present" : "low");
        board_delay_ms(1000U);
    }
}
