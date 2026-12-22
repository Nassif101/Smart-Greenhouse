/*
 * outputs.c - PWM for the LED strips and fan, on/off for the pump (registers).
 *
 * TIM3 makes the LED signals and TIM4 the fan signal. They are separate timers
 * because all channels of one timer share the same frequency.
 */
#include "outputs.h"

#include "board_pins.h"
#include "stm32h7xx.h"

/* The bus of TIM3 and TIM4 (APB1) runs at 100 MHz. Timers get twice that,
 * because the bus clock is divided down (see board_clock.h). */
#define TIMER_CLOCK_HZ  200000000U
#define COUNTER_HZ      1000000U     /* the timers count once per microsecond */
#define LED_PERIOD      (COUNTER_HZ / LED_PWM_HZ)
#define FAN_PERIOD      (COUNTER_HZ / FAN_PWM_HZ)

_Static_assert(LED_PERIOD <= 65536U && FAN_PERIOD <= 65536U,
               "TIM3 and TIM4 are 16-bit: use a PWM frequency of 16 Hz or more");

/* RM0433, "General-purpose timers (TIM2/TIM3/TIM4/TIM5)", section "PWM mode". */
static void timer_init(TIM_TypeDef *tim, uint32_t period, bool active_high)
{
    tim->PSC = TIMER_CLOCK_HZ / COUNTER_HZ - 1U;
    tim->ARR = period - 1U;
    tim->CCR1 = 0U;
    tim->CCR2 = 0U;

    /* Channels 1 and 2 in PWM mode 1: on while counter < CCR. The preload bits
     * make a new CCR value wait for the next period, so no pulse is cut short. */
    tim->CCMR1 = (6U << TIM_CCMR1_OC1M_Pos) | TIM_CCMR1_OC1PE |
                 (6U << TIM_CCMR1_OC2M_Pos) | TIM_CCMR1_OC2PE;
    tim->CCER = TIM_CCER_CC1E | TIM_CCER_CC2E |
                (active_high ? 0U : (TIM_CCER_CC1P | TIM_CCER_CC2P));

    tim->EGR = TIM_EGR_UG;           /* load PSC, ARR and CCR now */
    tim->CR1 = TIM_CR1_ARPE | TIM_CR1_CEN;
}

/* RM0433, "General-purpose I/Os (GPIO)", registers AFR and MODER. */
static void pin_to_timer(GPIO_TypeDef *port, uint32_t pin)
{
    uint32_t shift = (pin % 8U) * 4U;
    port->AFR[pin / 8U] = (port->AFR[pin / 8U] & ~(0xFU << shift)) | (2U << shift);  /* AF2 */
    port->MODER = (port->MODER & ~(3U << (pin * 2U))) | (2U << (pin * 2U));
}

void outputs_init(void)
{
    /* RM0433, "Reset and Clock Control (RCC)", registers AHB4ENR and APB1LENR. */
    RCC->AHB4ENR  |= RCC_AHB4ENR_GPIOCEN | RCC_AHB4ENR_GPIODEN;
    RCC->APB1LENR |= RCC_APB1LENR_TIM3EN | RCC_APB1LENR_TIM4EN;
    (void)RCC->APB1LENR;             /* wait until the clocks are on */

    /* First give every output its "off" level, then connect the pins. */
    timer_init(TIM3, LED_PERIOD, LED_ACTIVE_HIGH);
    timer_init(TIM4, FAN_PERIOD, FAN_ACTIVE_HIGH);
    outputs_pump(false);

    pin_to_timer(LED1_PORT, LED1_PIN);
    pin_to_timer(LED2_PORT, LED2_PIN);
    pin_to_timer(FAN_PORT, FAN_PIN);
    PUMP_PORT->MODER = (PUMP_PORT->MODER & ~(3U << (PUMP_PIN * 2U))) |
                       (1U << (PUMP_PIN * 2U));
}

void outputs_led(int channel, float percent)
{
    uint32_t compare = pwm_compare(percent, LED_PERIOD);
    if (channel == 0) {
        TIM3->CCR1 = compare;
    } else {
        TIM3->CCR2 = compare;
    }
}

void outputs_fan(float percent)
{
    TIM4->CCR1 = pwm_compare(percent, FAN_PERIOD);
}

void outputs_pump(bool on)
{
    /* RM0433, "General-purpose I/Os (GPIO)", register BSRR:
     * the lower half sets a pin high, the upper half sets it low. */
    bool high = (on == (bool)PUMP_ACTIVE_HIGH);
    PUMP_PORT->BSRR = high ? (1U << PUMP_PIN) : (1U << (PUMP_PIN + 16U));
}

void outputs_all_off(void)
{
    outputs_pump(false);
    outputs_led(0, 0.0f);
    outputs_led(1, 0.0f);
    outputs_fan(0.0f);
}
