/*
 * link.h - The serial line to the STM32, 115200 baud.
 */
#ifndef LINK_H
#define LINK_H

void link_start(void);

/* The next complete line, or NULL if none is there after 20 ms. It stays valid until the
 * next call. Lines with a lost or damaged character are left out. */
const char *link_read_line(void);

/* Sends the line and a newline. Any task may call it. */
void link_write_line(const char *line);

#endif /* LINK_H */
