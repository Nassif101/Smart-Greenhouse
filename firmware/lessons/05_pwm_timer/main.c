/*
 * Lesson 05: Hardware Timer PWM (TIM3 CH3 on PB0 / LD1 Green)
 *
 * Goal:
 *   Generate a 1 kHz PWM signal in hardware using TIM3 Channel 3 routed to
 *   PB0 (AF2), smoothly ramping LD1 brightness up and down ("breathing" LED).
 *
 * Why this matters for the Smart Greenhouse:
 *   Exact same timer PWM mechanism drives the two constant-current LED strip
 *   drivers (LM3429) and the 12 V fan MOSFET PWM stage.
 *
 * Clock math (at 400 MHz SYSCLK, 100 MHz APB1):
 *   APB1 prescaler != /1  =>  TIM3 kernel clock = 2 * PCLK1 = 200 MHz
 *   PSC = 199             =>  counter clock     = 200 MHz / 200 = 1 MHz (1 us/tick)
 *   ARR = 999             =>  PWM period        = 1000 ticks = 1 ms (1 kHz)
 *   CCR3 = 0..1000        =>  duty cycle        = 0.0% .. 100.0%
 */
#include <stdint.h>

#include "board_clock.h"
#include "board_time.h"
#include "nucleo_h743zi2.h"
#include "stm32h7xx.h"

static void tim3_ch3_pwm_init(void)
{
    /* 1. Enable GPIOB (AHB4) and TIM3 (APB1L) clocks. */
    RCC->AHB4ENR  |= RCC_AHB4ENR_GPIOBEN;
    RCC->APB1LENR |= RCC_APB1LENR_TIM3EN;
    (void)RCC->APB1LENR;

    /* 2. Configure PB0 as Alternate Function 2 (TIM3_CH3). */
    GPIOB->MODER  = (GPIOB->MODER & ~(3UL << (0U * 2U))) | (2UL << (0U * 2U));
    GPIOB->AFR[0] = (GPIOB->AFR[0] & ~(0xFUL << (0U * 4U))) | (2UL << (0U * 4U));

    /* 3. Configure TIM3 for 1 kHz PWM with 1000 steps (0..1000). */
    TIM3->CR1  = 0U;
    TIM3->PSC  = 199U;  /* 200 MHz / (199 + 1) = 1 MHz */
    TIM3->ARR  = 999U;  /* 1 MHz / (999 + 1)   = 1 kHz */
    TIM3->CCR3 = 0U;

    /* Channel 3: PWM Mode 1 (OC3M = 0b110) + preload enable (OC3PE). */
    TIM3->CCMR2 = (6UL << TIM_CCMR2_OC3M_Pos) | TIM_CCMR2_OC3PE;
    TIM3->CCER  = TIM_CCER_CC3E; /* enable CH3 output */

    /* Enable auto-reload preload, force update to load PSC/ARR, start timer. */
    TIM3->CR1 |= TIM_CR1_ARPE;
    TIM3->EGR  = TIM_EGR_UG;
    TIM3->CR1 |= TIM_CR1_CEN;
}

int main(void)
{
    board_clock_init_400mhz();
    board_time_init();
    tim3_ch3_pwm_init();

    int32_t duty = 0;
    int32_t step = 10;

    for (;;) {
        TIM3->CCR3 = (uint32_t)duty;
        duty += step;
        if (duty >= 1000) {
            duty = 1000;
            step = -10;
        } else if (duty <= 0) {
            duty = 0;
            step = 10;
        }
        board_delay_ms(10U);
    }
}
