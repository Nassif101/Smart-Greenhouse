/*
 * board_time.h - Simple 1 ms SysTick timebase for bare-metal targets.
 *
 * Do NOT link this file into FreeRTOS targets (FreeRTOS owns SysTick_Handler).
 */
#ifndef BOARD_TIME_H
#define BOARD_TIME_H

#include <stdint.h>

void     board_time_init(void);
uint32_t board_millis(void);
void     board_delay_ms(uint32_t ms);

#endif /* BOARD_TIME_H */
