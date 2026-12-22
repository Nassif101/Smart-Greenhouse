/*
 * test_i2c_sensors.c - Raw sensor values to real units, and the SHT41 checksum.
 */
#include "i2c_sensors.h"
#include "test.h"

int main(void)
{
    /* The example from Sensirion's datasheet. */
    const uint8_t example[2] = {0xBE, 0xEF};
    CHECK(sht41_crc(example) == 0x92);

    CHECK_NEAR(sht41_temp_c(26214), 25.0f, 0.01f);
    CHECK_NEAR(sht41_temp_c(0), -45.0f, 0.01f);
    CHECK_NEAR(sht41_temp_c(65535), 130.0f, 0.01f);

    CHECK_NEAR(sht41_humidity(26214), 44.0f, 0.01f);
    CHECK(sht41_humidity(0) == 0.0f);          /* formula gives -6, limited to 0 */
    CHECK(sht41_humidity(65535) == 100.0f);    /* formula gives 119, limited to 100 */

    CHECK(veml7700_lux(0) == 0.0f);
    CHECK_NEAR(veml7700_lux(100), 219.2f, 0.1f);        /* 215.0 before correction */
    CHECK_NEAR(veml7700_lux(1000), 2451.6f, 0.5f);      /* 2150.4 */
    CHECK_NEAR(veml7700_lux(10000), 94427.0f, 10.0f);   /* 21504, near full sun */

    TEST_END();
}
