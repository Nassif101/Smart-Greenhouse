/*
 * Lesson 03: STM32H7 Clock Tree (64 MHz HSI -> 400 MHz PLL1)
 *
 * Goal:
 *   Bring the STM32H743 up from its 64 MHz reset clock to 400 MHz using
 *   HSE bypass (8 MHz MCO from ST-LINK/V3) and PLL1, then verify the clock
 *   using SysTick and UART output.
 *
 * Read platform/board/board_clock.c alongside this file to see every register
 * step: PWR LDO -> VOS1 -> HSEBYP -> PLL1 -> Flash 2WS -> bus prescalers -> SW.
 */
#include <stdio.h>

#include "board_clock.h"
#include "board_time.h"
#include "board_uart.h"
#include "nucleo_h743zi2.h"
#include "stm32h7xx.h"

int main(void)
{
    nucleo_leds_init();

    /* Switch from 64 MHz HSI to 400 MHz PLL1 (200 MHz HCLK, 100 MHz APB1..4). */
    board_clock_init_400mhz();

    /* Initialise SysTick and USART3 AFTER the clock switch so their dividers
     * are computed from the new frequencies. */
    board_time_init();
    board_uart_init(115200U);

    printf("\n=== Lesson 03: STM32H743 Clock Tree ===\n");
    printf("SystemCoreClock (CPU) : %lu Hz\n", (unsigned long)SystemCoreClock);
    printf("SystemD2Clock   (HCLK): %lu Hz\n", (unsigned long)SystemD2Clock);
    printf("PCLK1           (APB1): %lu Hz\n", (unsigned long)board_clock_get_pclk1_hz());

    for (;;) {
        led_toggle(LD1_GREEN_PORT, LD1_GREEN_PIN);
        printf("uptime = %lu ms\n", (unsigned long)board_millis());
        board_delay_ms(1000U);
    }
}
