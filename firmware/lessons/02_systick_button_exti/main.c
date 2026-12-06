/*
 * Lesson 02: SysTick 1 ms Timebase + User Button EXTI Interrupt
 *
 * Goal:
 *   Replace busy-wait delay loops with hardware interrupts:
 *     - SysTick fires every 1 ms (provided by board_time.c)
 *     - Pressing User Button B1 (PC13) triggers EXTI15_10_IRQHandler, cycling
 *       the blink period of LD1 Green between 100 ms, 250 ms, and 500 ms.
 *
 * Concepts covered:
 *   1. Non-blocking periodic timing with millis().
 *   2. Routing a GPIO pin (PC13) to EXTI line 13 via SYSCFG->EXTICR[3].
 *   3. Configuring EXTI rising-edge trigger + NVIC priority and enable.
 *   4. Simple software debounce inside an ISR using the SysTick counter.
 */
#include <stdint.h>

#include "board_time.h"
#include "nucleo_h743zi2.h"
#include "stm32h7xx.h"

static const uint32_t k_periods_ms[] = {500U, 250U, 100U};
static volatile uint32_t s_period_idx = 0U;
static volatile uint32_t s_last_press_ms = 0U;

static void button_exti_init(void)
{
    /* Enable GPIOC (AHB4) and SYSCFG (APB4) clocks. */
    RCC->AHB4ENR |= RCC_AHB4ENR_GPIOCEN;
    RCC->APB4ENR |= RCC_APB4ENR_SYSCFGEN;
    (void)RCC->APB4ENR;

    /* PC13 as input (MODER = 0b00). NUCLEO-H743ZI2 has an external pull-down. */
    GPIOC->MODER &= ~(3UL << (USER_BTN_PIN * 2U));

    /* Route Port C (value 2) to EXTI13 in SYSCFG->EXTICR[3] (bits 7:4). */
    SYSCFG->EXTICR[3] = (SYSCFG->EXTICR[3] & ~SYSCFG_EXTICR4_EXTI13) |
                        SYSCFG_EXTICR4_EXTI13_PC;

    /* Trigger on rising edge (button pressed = HIGH) and unmask EXTI line 13. */
    EXTI->RTSR1    |= (1UL << USER_BTN_PIN);
    EXTI->FTSR1    &= ~(1UL << USER_BTN_PIN);
    EXTI_D1->IMR1  |= (1UL << USER_BTN_PIN);

    /* Enable EXTI15_10 in the Cortex-M7 NVIC. */
    NVIC_SetPriority(EXTI15_10_IRQn, 6U);
    NVIC_EnableIRQ(EXTI15_10_IRQn);
}

void EXTI15_10_IRQHandler(void)
{
    if ((EXTI_D1->PR1 & (1UL << USER_BTN_PIN)) != 0U) {
        /* Clear pending flag by writing 1. */
        EXTI_D1->PR1 = (1UL << USER_BTN_PIN);

        uint32_t now = board_millis();
        if ((uint32_t)(now - s_last_press_ms) > 150U) {
            s_last_press_ms = now;
            s_period_idx = (s_period_idx + 1U) % 3U;
            led_toggle(LD2_YELLOW_PORT, LD2_YELLOW_PIN);
        }
    }
}

int main(void)
{
    nucleo_leds_init();
    board_time_init(); /* 1 ms SysTick at 64 MHz HSI */
    button_exti_init();

    uint32_t last_toggle = board_millis();
    for (;;) {
        uint32_t now = board_millis();
        if ((uint32_t)(now - last_toggle) >= k_periods_ms[s_period_idx]) {
            last_toggle = now;
            led_toggle(LD1_GREEN_PORT, LD1_GREEN_PIN);
        }
        __WFI(); /* sleep until next SysTick or button interrupt */
    }
}
