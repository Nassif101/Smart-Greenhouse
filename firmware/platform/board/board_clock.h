/*
 * board_clock.h - Bare-metal STM32H743 clock configuration for NUCLEO-H743ZI2.
 */
#ifndef BOARD_CLOCK_H
#define BOARD_CLOCK_H

#include <stdint.h>

/* Configure PLL1 from the ST-LINK 8 MHz MCO (HSE bypass) to run at:
 *   SYSCLK / CPU : 400 MHz  (safe on both STM32H743 Rev Y and Rev V at VOS1)
 *   HCLK / AXI   : 200 MHz
 *   APB1..4      : 100 MHz  (timer clocks = 200 MHz)
 * Updates SystemCoreClock and SystemD2Clock before returning.
 */
void board_clock_init_400mhz(void);

/* Helper returning the current APB1 peripheral clock (PCLK1) in Hz. */
uint32_t board_clock_get_pclk1_hz(void);

#endif /* BOARD_CLOCK_H */
