/*
 * Lesson 06 (Variant A): Direct CMSIS Register Access
 *
 * Compare main_reg.c, main_ll.c, and main_hal.c side by side!
 * All three do the exact same job at the default 64 MHz HSI clock:
 *   - Toggle LD1 Green (PB0) every 500 ms
 *   - Transmit a line over USART3 (PD8 TX, 115200 8N1, ST-LINK VCP)
 *
 * Also compare the compiled flash/RAM sizes printed by CMake after building.
 */
#include <stdint.h>

#include "stm32h7xx.h"

static volatile uint32_t s_ms = 0U;

void SysTick_Handler(void)
{
    s_ms++;
}

static void delay_ms(uint32_t ms)
{
    uint32_t start = s_ms;
    while ((uint32_t)(s_ms - start) < ms) {
        __WFI();
    }
}

static void usart3_send(const char *s)
{
    while (*s != '\0') {
        while ((USART3->ISR & USART_ISR_TXE_TXFNF) == 0U) {
        }
        USART3->TDR = (uint8_t)(*s++);
    }
}

int main(void)
{
    /* 1 ms SysTick at 64 MHz HSI */
    (void)SysTick_Config(64000000U / 1000U);

    /* Clocks: GPIOB (LD1), GPIOD (USART3 TX), USART3 */
    RCC->AHB4ENR  |= RCC_AHB4ENR_GPIOBEN | RCC_AHB4ENR_GPIODEN;
    RCC->APB1LENR |= RCC_APB1LENR_USART3EN;
    (void)RCC->APB1LENR;

    /* PB0 -> output */
    GPIOB->MODER = (GPIOB->MODER & ~(3UL << 0U)) | (1UL << 0U);

    /* PD8 -> AF7 (USART3_TX) */
    GPIOD->MODER  = (GPIOD->MODER & ~(3UL << (8U * 2U))) | (2UL << (8U * 2U));
    GPIOD->AFR[1] = (GPIOD->AFR[1] & ~(0xFUL << 0U)) | (7UL << 0U);

    /* USART3: 115200 8N1 from 64 MHz PCLK1 */
    USART3->CR1 = 0U;
    USART3->BRR = (64000000U + 57600U) / 115200U;
    USART3->CR1 = USART_CR1_TE | USART_CR1_UE;

    for (;;) {
        GPIOB->ODR ^= (1UL << 0U);
        usart3_send("[REG] LD1 toggled\r\n");
        delay_ms(500U);
    }
}
