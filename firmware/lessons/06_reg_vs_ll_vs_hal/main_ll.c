/*
 * Lesson 06 (Variant B): ST Low-Layer (LL) Drivers
 *
 * Compare with main_reg.c and main_hal.c:
 *   LL wraps register bitfields in thin inline functions and optional init
 *   structs. Almost zero overhead compared to raw registers, much harder to
 *   make a bit-shift typo, and still directly mirrors the reference manual.
 */
#include <stdint.h>

#include "stm32h7xx_ll_bus.h"
#include "stm32h7xx_ll_gpio.h"
#include "stm32h7xx_ll_usart.h"
#include "stm32h7xx_ll_utils.h"

static void usart3_send(const char *s)
{
    while (*s != '\0') {
        while (!LL_USART_IsActiveFlag_TXE_TXFNF(USART3)) {
        }
        LL_USART_TransmitData8(USART3, (uint8_t)(*s++));
    }
}

int main(void)
{
    /* LL provides a 1 ms blocking delay built on SysTick (no ISR needed). */
    LL_Init1msTick(64000000U);

    /* Clocks */
    LL_AHB4_GRP1_EnableClock(LL_AHB4_GRP1_PERIPH_GPIOB | LL_AHB4_GRP1_PERIPH_GPIOD);
    LL_APB1_GRP1_EnableClock(LL_APB1_GRP1_PERIPH_USART3);

    /* PB0 -> output */
    LL_GPIO_SetPinMode(GPIOB, LL_GPIO_PIN_0, LL_GPIO_MODE_OUTPUT);
    LL_GPIO_SetPinOutputType(GPIOB, LL_GPIO_PIN_0, LL_GPIO_OUTPUT_PUSHPULL);

    /* PD8 -> AF7 (USART3_TX) */
    LL_GPIO_SetPinMode(GPIOD, LL_GPIO_PIN_8, LL_GPIO_MODE_ALTERNATE);
    LL_GPIO_SetAFPin_8_15(GPIOD, LL_GPIO_PIN_8, LL_GPIO_AF_7);

    /* USART3: 115200 8N1 from 64 MHz PCLK1 */
    LL_USART_InitTypeDef usart_cfg = {0};
    usart_cfg.PrescalerValue      = LL_USART_PRESCALER_DIV1;
    usart_cfg.BaudRate            = 115200U;
    usart_cfg.DataWidth           = LL_USART_DATAWIDTH_8B;
    usart_cfg.StopBits            = LL_USART_STOPBITS_1;
    usart_cfg.Parity              = LL_USART_PARITY_NONE;
    usart_cfg.TransferDirection   = LL_USART_DIRECTION_TX;
    usart_cfg.HardwareFlowControl = LL_USART_HWCONTROL_NONE;
    usart_cfg.OverSampling        = LL_USART_OVERSAMPLING_16;
    LL_USART_Init(USART3, &usart_cfg);
    LL_USART_Enable(USART3);

    for (;;) {
        LL_GPIO_TogglePin(GPIOB, LL_GPIO_PIN_0);
        usart3_send("[LL]  LD1 toggled\r\n");
        LL_mDelay(500U);
    }
}
