/*
 * analog.c - ADC1 for soil moisture and pump current, one pin for the float
 *            switch (registers).
 */
#include "analog.h"

#include "board_pins.h"
#include "stm32h7xx.h"

/* Upper limits for the wait loops, so a broken ADC cannot stop the program.
 * One turn takes very roughly 0.1 us. Calibration needs about 20 ms and a
 * conversion about 50 us, so both limits leave plenty of room. READ_LIMIT must
 * also stay short, because the control task runs every 20 ms. */
#define START_LIMIT  2000000U
#define READ_LIMIT   5000U

#define SOIL_SAMPLES 16U

/* Reported when the ADC fails, so that the overcurrent rule stops the pump. */
#define AMPS_IF_ADC_FAILS 99.0f

/* Waits until the bits in `mask` are all set (or all clear). */
static bool wait_for(volatile uint32_t *reg, uint32_t mask, bool set, uint32_t limit)
{
    while (limit-- > 0U) {
        if ((*reg & mask) == (set ? mask : 0U)) {
            return true;
        }
    }
    return false;
}

void analog_init(void)
{
    /* RM0433, "Reset and Clock Control (RCC)". The ADC gets the 64 MHz
     * internal oscillator (per_ck), independent of the CPU clock. */
    RCC->AHB4ENR |= RCC_AHB4ENR_GPIOAEN | RCC_AHB4ENR_GPIOCEN | RCC_AHB4ENR_GPIOEEN;
    RCC->AHB1ENR |= RCC_AHB1ENR_ADC12EN;
    RCC->D3CCIPR = (RCC->D3CCIPR & ~RCC_D3CCIPR_ADCSEL) | (2U << RCC_D3CCIPR_ADCSEL_Pos);
    (void)RCC->AHB1ENR;

    /* RM0433, "General-purpose I/Os (GPIO)", registers MODER and PUPDR. */
    SOIL_PORT->MODER         |= 3U << (SOIL_PIN * 2U);           /* analog */
    PUMP_CURRENT_PORT->MODER |= 3U << (PUMP_CURRENT_PIN * 2U);   /* analog */
    FLOAT_SWITCH_PORT->PUPDR = (FLOAT_SWITCH_PORT->PUPDR & ~(3U << (FLOAT_SWITCH_PIN * 2U))) |
                               (1U << (FLOAT_SWITCH_PIN * 2U));  /* pull-up */
    FLOAT_SWITCH_PORT->MODER &= ~(3U << (FLOAT_SWITCH_PIN * 2U));    /* input */

    /* RM0433, "Analog-to-digital converters (ADC)", in the order the manual
     * gives: wake up, start the regulator, calibrate, enable. */

    /* 64 MHz / 4 = 16 MHz. Chip revision V then halves it again, to 8 MHz. */
    ADC12_COMMON->CCR = 2U << ADC_CCR_PRESC_Pos;

    ADC1->CR = 0U;                                   /* leave deep power-down */
    ADC1->CR = ADC_CR_ADVREGEN | ADC_CR_BOOST_0;     /* regulator on, speed range */
    /* Chip revision Y does not have this ready bit. The limit is then the wait. */
    (void)wait_for(&ADC1->ISR, ADC_ISR_LDORDY, true, READ_LIMIT);

    ADC1->CR |= ADC_CR_ADCALLIN;                     /* include linearity */
    ADC1->CR |= ADC_CR_ADCAL;
    (void)wait_for(&ADC1->CR, ADC_CR_ADCAL, false, START_LIMIT);

    ADC1->ISR = ADC_ISR_ADRDY;                       /* writing 1 clears it */
    /* The ADC ignores ADEN for 4 of its clocks after calibration, so keep asking. */
    for (uint32_t i = 0U; i < READ_LIMIT && (ADC1->ISR & ADC_ISR_ADRDY) == 0U; i++) {
        ADC1->CR |= ADC_CR_ADEN;
    }

    /* 16-bit single conversions; a new result may replace an unread one. */
    ADC1->CFGR = ADC_CFGR_OVRMOD;
    ADC1->PCSEL = (1U << SOIL_ADC_INPUT) | (1U << PUMP_CURRENT_ADC_INPUT);

    /* Sample each input for 387.5 ADC clocks, about 50 us at 8 MHz. Slow, but the
     * soil sensor cannot charge the ADC quickly. SMPR2 covers inputs 10 to 19. */
    ADC1->SMPR2 = (6U << ((SOIL_ADC_INPUT - 10U) * 3U)) |
                  (6U << ((PUMP_CURRENT_ADC_INPUT - 10U) * 3U));
}

/* If anything above failed, the conversion never ends and this returns false. */
static bool read_adc(uint32_t input, uint16_t *value)
{
    ADC1->SQR1 = input << ADC_SQR1_SQ1_Pos;          /* a sequence of one input */
    ADC1->CR |= ADC_CR_ADSTART;
    if (!wait_for(&ADC1->ISR, ADC_ISR_EOC, true, READ_LIMIT)) {
        return false;
    }
    *value = (uint16_t)ADC1->DR;                     /* reading DR clears EOC */
    return true;
}

uint16_t analog_soil_raw(void)
{
    uint32_t sum = 0U;
    for (uint32_t i = 0U; i < SOIL_SAMPLES; i++) {
        uint16_t value;
        if (!read_adc(SOIL_ADC_INPUT, &value)) {
            return 0U;
        }
        sum += value;
    }
    return (uint16_t)(sum / SOIL_SAMPLES);
}

float analog_pump_amps(void)
{
#if PUMP_CURRENT_FITTED
    uint16_t value;
    if (!read_adc(PUMP_CURRENT_ADC_INPUT, &value)) {
        return AMPS_IF_ADC_FAILS;
    }
    return (float)value * (3.3f / 65535.0f) * PUMP_AMPS_PER_VOLT;
#else
    return 0.0f;
#endif
}

bool analog_water_present(void)
{
    /* The closed switch pulls the pin to ground. A cut wire reads as "low". */
    return (FLOAT_SWITCH_PORT->IDR & (1U << FLOAT_SWITCH_PIN)) == 0U;
}
