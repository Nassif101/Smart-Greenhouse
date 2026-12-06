/*
 * board_uart.h - Bare-metal USART3 driver for the ST-LINK/V3 Virtual COM Port.
 *
 * Linking board_uart.c also overrides newlib's weak _write(), so standard
 * printf() prints straight to the USB serial terminal (e.g. `tio`).
 */
#ifndef BOARD_UART_H
#define BOARD_UART_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

void board_uart_init(uint32_t baudrate);
void board_uart_putc(char c);
void board_uart_puts(const char *s);
void board_uart_write(const uint8_t *data, size_t len);
bool board_uart_try_getc(char *out);

#endif /* BOARD_UART_H */
