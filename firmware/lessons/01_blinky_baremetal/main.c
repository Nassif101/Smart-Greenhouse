/*
 * Lesson 01: Bare-Metal Blinky (Register Level)
 *
 * Goal:
 *   Blink all three on-board LEDs on the NUCLEO-H743ZI2 using ONLY the
 *   CMSIS register definitions - no HAL, no LL, no RTOS, no clock changes.
 *
 * Concepts covered:
 *   1. Peripheral clock gating (RCC->AHB4ENR): peripherals are off at reset.
 *   2. GPIO mode configuration (MODER): 2 bits per pin (01 = output).
 *   3. Atomic bit set/reset (BSRR) vs read-modify-write (ODR).
 *
 * Hardware (NUCLEO-H743ZI2 / MB1364):
 *   LD1 Green  -> PB0
 *   LD2 Yellow -> PE1
 *   LD3 Red    -> PB14
 */
#include <stdint.h>

#include "stm32h7xx.h"

static void delay_cycles(volatile uint32_t count)
{
    while (count > 0U) {
        __NOP();
        count--;
    }
}

int main(void)
{
    /* 1. Enable the AHB4 bus clocks for GPIOB and GPIOE. */
    RCC->AHB4ENR |= RCC_AHB4ENR_GPIOBEN | RCC_AHB4ENR_GPIOEEN;
    (void)RCC->AHB4ENR; /* dummy read ensures clock is active before GPIO access */

    /* 2. Configure PB0, PB14, and PE1 as general-purpose outputs (MODER = 0b01). */
    GPIOB->MODER = (GPIOB->MODER & ~(3UL << (0U * 2U)))  | (1UL << (0U * 2U));
    GPIOB->MODER = (GPIOB->MODER & ~(3UL << (14U * 2U))) | (1UL << (14U * 2U));
    GPIOE->MODER = (GPIOE->MODER & ~(3UL << (1U * 2U)))  | (1UL << (1U * 2U));

    /* 3. Walk a light across LD1 -> LD2 -> LD3 using atomic BSRR writes.
     *    Lower 16 bits of BSRR set the pin HIGH; upper 16 bits reset it LOW. */
    for (;;) {
        GPIOB->BSRR = (1UL << 0U);          /* LD1 ON  */
        delay_cycles(4000000U);
        GPIOB->BSRR = (1UL << (0U + 16U));  /* LD1 OFF */

        GPIOE->BSRR = (1UL << 1U);          /* LD2 ON  */
        delay_cycles(4000000U);
        GPIOE->BSRR = (1UL << (1U + 16U));  /* LD2 OFF */

        GPIOB->BSRR = (1UL << 14U);         /* LD3 ON  */
        delay_cycles(4000000U);
        GPIOB->BSRR = (1UL << (14U + 16U)); /* LD3 OFF */
    }
}
