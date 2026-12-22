/*
 * Lesson 11: I2C sensors with ST's HAL library
 *
 * Goal:
 *   Find the sensors on the bus, then read them once per second.
 *       tio -b 115200 /dev/cu.usbmodem*
 *
 * Wiring:
 *   SCL -> PB8, SDA -> PB9, 3.3 V and ground.
 *   SHT41 answers at 0x44 and VEML7700 at 0x10.
 *
 * Try:
 *   Breathe on the SHT41. Cover the VEML7700. Unplug one and plug it back in.
 */
#include <stdio.h>
#include <stdlib.h>

#include "FreeRTOS.h"
#include "task.h"

#include "board_clock.h"
#include "board_uart.h"
#include "i2c_sensors.h"

/* This C library leaves out %f to save space, so print one decimal by hand. */
static void print_value(const char *name, float value, const char *unit)
{
    int tenths = (int)(value * 10.0f + (value < 0.0f ? -0.5f : 0.5f));
    printf("%s %s%d.%d %s   ", name, tenths < 0 ? "-" : "", abs(tenths) / 10,
           abs(tenths) % 10, unit);
}

static void sensor_task(void *arg)
{
    (void)arg;
    i2c_sensors_init();

    printf("\n=== Lesson 11: I2C sensors ===\nFound:");
    for (uint8_t address = 0x08U; address < 0x78U; address++) {
        if (i2c_probe(address)) {
            printf(" 0x%02X", address);
        }
    }
    printf("\n");

    for (;;) {
        float temp, humidity, lux;
        if (sht41_read(&temp, &humidity)) {
            print_value("air", temp, "C");
            print_value("humidity", humidity, "%");
        } else {
            printf("SHT41 failed   ");
        }
        if (veml7700_read(&lux)) {
            print_value("light", lux, "lux");
        } else {
            printf("VEML7700 failed");   /* normal for the very first reading */
        }
        printf("\n");
        vTaskDelay(pdMS_TO_TICKS(1000U));
    }
}

int main(void)
{
    board_clock_init_400mhz();
    board_uart_init(115200U);
    xTaskCreate(sensor_task, "sensors", 512, NULL, 1, NULL);
    vTaskStartScheduler();
    for (;;) {
    }
}
