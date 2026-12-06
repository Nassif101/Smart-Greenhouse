/*
 * nucleo_h743zi2.h - On-board pin definitions for ST NUCLEO-H743ZI2 (MB1364).
 *
 * Reference: UM2407 (STM32H7 Nucleo-144 boards user manual).
 * Note: LD2 is PE1 (yellow) on NUCLEO-H743ZI2 (MB1364), NOT PB7 (which was on
 * the older MB1137 NUCLEO-H743ZI).
 */
#ifndef NUCLEO_H743ZI2_H
#define NUCLEO_H743ZI2_H

#include "stm32h7xx.h"

/* ---- On-board LEDs (active high) ------------------------------------- */
#define LD1_GREEN_PORT   GPIOB
#define LD1_GREEN_PIN    0U   /* PB0 - also TIM3_CH3 (AF2) */

#define LD2_YELLOW_PORT  GPIOE
#define LD2_YELLOW_PIN   1U   /* PE1 */

#define LD3_RED_PORT     GPIOB
#define LD3_RED_PIN      14U  /* PB14 */

/* ---- User push-button B1 (active high, external pull-down on board) -- */
#define USER_BTN_PORT    GPIOC
#define USER_BTN_PIN     13U  /* PC13 */

/* ---- ST-LINK/V3 Virtual COM Port (USART3, AF7) ----------------------- */
#define VCP_USART        USART3
#define VCP_TX_PORT      GPIOD
#define VCP_TX_PIN       8U   /* PD8, AF7 = USART3_TX */
#define VCP_RX_PORT      GPIOD
#define VCP_RX_PIN       9U   /* PD9, AF7 = USART3_RX */
#define VCP_AF           7U

/* ---- Simple register helpers for on-board LEDs ----------------------- */
static inline void nucleo_leds_init(void)
{
    RCC->AHB4ENR |= RCC_AHB4ENR_GPIOBEN | RCC_AHB4ENR_GPIOEEN;
    (void)RCC->AHB4ENR; /* read-back delay for peripheral clock enable */

    /* PB0 -> general-purpose output (MODER = 0b01) */
    GPIOB->MODER = (GPIOB->MODER & ~(3UL << (LD1_GREEN_PIN * 2U))) |
                   (1UL << (LD1_GREEN_PIN * 2U));
    /* PB14 -> general-purpose output */
    GPIOB->MODER = (GPIOB->MODER & ~(3UL << (LD3_RED_PIN * 2U))) |
                   (1UL << (LD3_RED_PIN * 2U));
    /* PE1 -> general-purpose output */
    GPIOE->MODER = (GPIOE->MODER & ~(3UL << (LD2_YELLOW_PIN * 2U))) |
                   (1UL << (LD2_YELLOW_PIN * 2U));
}

static inline void led_on(GPIO_TypeDef *port, uint32_t pin)
{
    port->BSRR = (1UL << pin);
}

static inline void led_off(GPIO_TypeDef *port, uint32_t pin)
{
    port->BSRR = (1UL << (pin + 16U));
}

static inline void led_toggle(GPIO_TypeDef *port, uint32_t pin)
{
    port->ODR ^= (1UL << pin);
}

#endif /* NUCLEO_H743ZI2_H */
