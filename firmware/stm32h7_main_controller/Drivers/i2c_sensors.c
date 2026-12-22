/*
 * i2c_sensors.c - SHT41 and VEML7700 on I2C1.
 *
 * This is the only driver that uses ST's HAL library. Compare it with
 * outputs.c or analog.c: HAL hides the registers behind a "handle" structure
 * and functions that already deal with timeouts and errors.
 */
#include "i2c_sensors.h"

#include "FreeRTOS.h"
#include "task.h"

#include "board_pins.h"
#include "stm32h7xx_hal.h"

/* HAL wants the 7-bit address moved up by one bit, to make room for read/write. */
#define SHT41_ADDRESS     (0x44U << 1)
#define VEML7700_ADDRESS  (0x10U << 1)

#define SHT41_MEASURE     0xFDU     /* high precision, takes up to 8.3 ms */
#define VEML7700_CONFIG   0x00U     /* register numbers */
#define VEML7700_LIGHT    0x04U
#define VEML7700_SETTINGS 0x1300U   /* gain 1/8, 25 ms, switched on */

#define TIMEOUT_MS        50U

static I2C_HandleTypeDef i2c;

/* HAL normally counts milliseconds with SysTick, but FreeRTOS owns that timer.
 * HAL's own version of this function is "weak", so this one replaces it. */
uint32_t HAL_GetTick(void)
{
    return xTaskGetTickCount();
}

/* HAL_I2C_Init calls this to set up the I2C clock and the pins. The clock of
 * GPIOB itself is already on, from free_bus. */
void HAL_I2C_MspInit(I2C_HandleTypeDef *handle)
{
    (void)handle;
    __HAL_RCC_I2C1_CLK_ENABLE();

    GPIO_InitTypeDef pins = {
        .Pin = (1U << I2C_SCL_PIN) | (1U << I2C_SDA_PIN),
        .Mode = GPIO_MODE_AF_OD,    /* open drain: devices only ever pull low */
        .Pull = GPIO_PULLUP,        /* weak; sensor boards have stronger ones */
        .Speed = GPIO_SPEED_FREQ_LOW,
        .Alternate = GPIO_AF4_I2C1,
    };
    HAL_GPIO_Init(I2C_PORT, &pins);
}

/* If the STM32 restarts in the middle of a transfer, a sensor may still hold the
 * data line low and block the bus. Clock pulses let it finish its byte. Stop as
 * soon as the line is free: one pulse more could make it answer again. */
static void free_bus(void)
{
    __HAL_RCC_GPIOB_CLK_ENABLE();

    GPIO_InitTypeDef pins = {
        .Pin = (1U << I2C_SCL_PIN) | (1U << I2C_SDA_PIN),
        .Mode = GPIO_MODE_OUTPUT_OD,
        .Pull = GPIO_PULLUP,
        .Speed = GPIO_SPEED_FREQ_LOW,
    };
    HAL_GPIO_WritePin(I2C_PORT, pins.Pin, GPIO_PIN_SET);    /* high = let go */
    HAL_GPIO_Init(I2C_PORT, &pins);

    for (int i = 0; i < 9 && HAL_GPIO_ReadPin(I2C_PORT, 1U << I2C_SDA_PIN) == GPIO_PIN_RESET; i++) {
        HAL_GPIO_WritePin(I2C_PORT, 1U << I2C_SCL_PIN, GPIO_PIN_RESET);
        vTaskDelay(1);
        HAL_GPIO_WritePin(I2C_PORT, 1U << I2C_SCL_PIN, GPIO_PIN_SET);
        vTaskDelay(1);
    }
}

void i2c_sensors_init(void)
{
    free_bus();

    i2c.Instance = I2C1;
    i2c.Init.Timing = 0x90C22731U;  /* 100 kHz from the 100 MHz bus clock */
    i2c.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
    i2c.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
    i2c.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
    i2c.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
    (void)HAL_I2C_Init(&i2c);       /* if this fails, every read fails too */
}

/* Passes the result on. After three failures in a row it starts the bus again. */
static bool check(bool ok)
{
    static int failures = 0;
    failures = ok ? 0 : failures + 1;
    if (failures == 3) {
        failures = 0;
        (void)HAL_I2C_DeInit(&i2c);
        i2c_sensors_init();
    }
    return ok;
}

bool sht41_read(float *temp_c, float *humidity_pct)
{
    uint8_t command = SHT41_MEASURE;
    uint8_t d[6];   /* temperature, checksum, humidity, checksum */

    if (HAL_I2C_Master_Transmit(&i2c, SHT41_ADDRESS, &command, 1U, TIMEOUT_MS) != HAL_OK) {
        return check(false);
    }
    vTaskDelay(pdMS_TO_TICKS(10U));
    if (HAL_I2C_Master_Receive(&i2c, SHT41_ADDRESS, d, sizeof d, TIMEOUT_MS) != HAL_OK ||
        sht41_crc(&d[0]) != d[2] || sht41_crc(&d[3]) != d[5]) {
        return check(false);
    }
    *temp_c = sht41_temp_c((uint16_t)((d[0] << 8) | d[1]));
    *humidity_pct = sht41_humidity((uint16_t)((d[3] << 8) | d[4]));
    return check(true);
}

bool veml7700_read(float *lux)
{
    uint8_t d[2];   /* this sensor sends the low byte first */

    if (HAL_I2C_Mem_Read(&i2c, VEML7700_ADDRESS, VEML7700_CONFIG, I2C_MEMADD_SIZE_8BIT,
                         d, sizeof d, TIMEOUT_MS) != HAL_OK) {
        return check(false);
    }
    if (((d[1] << 8) | d[0]) != VEML7700_SETTINGS) {
        /* It has just been powered up, perhaps after being unplugged, and is
         * still switched off. Set it up now; the next reading will be good. */
        uint8_t message[3] = {VEML7700_CONFIG, VEML7700_SETTINGS & 0xFFU, VEML7700_SETTINGS >> 8};
        (void)HAL_I2C_Master_Transmit(&i2c, VEML7700_ADDRESS, message, sizeof message, TIMEOUT_MS);
        return false;
    }
    if (HAL_I2C_Mem_Read(&i2c, VEML7700_ADDRESS, VEML7700_LIGHT, I2C_MEMADD_SIZE_8BIT,
                         d, sizeof d, TIMEOUT_MS) != HAL_OK) {
        return check(false);
    }
    *lux = veml7700_lux((uint16_t)((d[1] << 8) | d[0]));
    return check(true);
}

bool i2c_probe(uint8_t address)
{
    return HAL_I2C_IsDeviceReady(&i2c, (uint16_t)(address << 1), 1U, TIMEOUT_MS) == HAL_OK;
}
