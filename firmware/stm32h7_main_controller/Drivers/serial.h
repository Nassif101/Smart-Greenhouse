/*
 * serial.h - The serial line to the ESP32, 115200 baud.
 *
 * Interrupts move the characters. The program only touches two ring buffers in
 * memory, so it never waits for the slow line.
 */
#ifndef SERIAL_H
#define SERIAL_H

#include <stdbool.h>

#define SERIAL_TX_SIZE 4096U    /* room for one full report, see test_messages.c */

/* USART2, or the USB console if LINK_ON_USB is 1 (see board_pins.h). */
void serial_init(void);

/* The next received character. False if there is none. */
bool serial_read(char *ch);

/* Sends the line and a newline. False if there is no room for all of it; then
 * nothing is sent. Call it from one task only. */
bool serial_write_line(const char *line);

/* True if nothing is waiting to be sent. */
bool serial_idle(void);

#endif /* SERIAL_H */
