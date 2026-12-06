/*
 * board_time.c - 1 ms SysTick counter and blocking delay for bare-metal code.
 */
#include "board_time.h"

#include "stm32h7xx.h"

static volatile uint32_t s_ticks_ms = 0U;

void SysTick_Handler(void)
{
    s_ticks_ms++;
}

void board_time_init(void)
{
    /* Configure SysTick for a 1 kHz interrupt using the current SystemCoreClock. */
    (void)SysTick_Config(SystemCoreClock / 1000U);
}

uint32_t board_millis(void)
{
    return s_ticks_ms;
}

void board_delay_ms(uint32_t ms)
{
    uint32_t start = s_ticks_ms;
    while ((uint32_t)(s_ticks_ms - start) < ms) {
        __WFI();
    }
}
