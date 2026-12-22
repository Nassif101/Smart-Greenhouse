/*
 * i2c_sensors.h - Air temperature and humidity (SHT41), light (VEML7700).
 *
 * Call these only from one FreeRTOS task: HAL's timeouts use the FreeRTOS tick,
 * which does not run before the scheduler has started.
 */
#ifndef I2C_SENSORS_H
#define I2C_SENSORS_H

#include <stdbool.h>
#include <stdint.h>

void i2c_sensors_init(void);
bool sht41_read(float *temp_c, float *humidity_pct);
bool veml7700_read(float *lux);     /* false once after power-up, while it is set up */
bool i2c_probe(uint8_t address);    /* does anything answer at this address? */

/* SHT41 datasheet, "Checksum calculation": CRC-8, polynomial 0x31, start 0xFF. */
static inline uint8_t sht41_crc(const uint8_t bytes[2])
{
    uint8_t crc = 0xFFU;
    for (int i = 0; i < 2; i++) {
        crc ^= bytes[i];
        for (int bit = 0; bit < 8; bit++) {
            bool top_bit = (crc & 0x80U) != 0U;
            crc = (uint8_t)(crc << 1);
            if (top_bit) {
                crc ^= 0x31U;
            }
        }
    }
    return crc;
}

/* SHT41 datasheet, "Conversion of signal output". */
static inline float sht41_temp_c(uint16_t raw)
{
    return -45.0f + 175.0f * (float)raw / 65535.0f;
}

static inline float sht41_humidity(uint16_t raw)
{
    float h = -6.0f + 125.0f * (float)raw / 65535.0f;
    return (h < 0.0f) ? 0.0f : (h > 100.0f) ? 100.0f : h;
}

/* Vishay application note 84323. Its resolution table gives 2.1504 lux per count
 * for gain 1/8 and 25 ms. Above about 1000 lux the sensor reads too low, so the
 * note adds a correction formula: 6.0135e-13 x^4 - 9.3924e-9 x^3 + ...
 * Written with brackets like this, it needs only four multiplications. */
static inline float veml7700_lux(uint16_t raw)
{
    float x = (float)raw * 2.1504f;
    return (((6.0135e-13f * x - 9.3924e-9f) * x + 8.1488e-5f) * x + 1.0023f) * x;
}

#endif /* I2C_SENSORS_H */
