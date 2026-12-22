/*
 * messages.h - The JSON lines between the STM32 and the ESP32.
 *
 *   characters -> line_feed() -> line -> messages_parse() -> command_t
 *   report_t -> messages_changes(), messages_sensors(), ... -> lines
 */
#ifndef MESSAGES_H
#define MESSAGES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "control.h"

#define LINE_MAX_LEN 256        /* without the newline */

typedef enum { LINE_NONE, LINE_READY, LINE_TOO_LONG } line_result_t;

typedef struct {
    char text[LINE_MAX_LEN + 1];
    size_t len;
    bool skipping;              /* too long: ignore everything up to the newline */
} line_reader_t;

/* Collects characters. After LINE_READY, text is valid until the next call. */
line_result_t line_feed(line_reader_t *r, char ch);

/* Returns NULL if the line is fine, otherwise the reason. The id is filled in
 * whenever there is one, because the answer needs it. */
const char *messages_parse(const char *line, command_t *out);

/* reason = NULL means accepted. */
void messages_ack(char *buf, size_t size, bool has_id, uint32_t id, const char *reason);

/* These write one or more lines with send(). They stop and return false as soon as
 * send() returns false, which means that there is no room for the line. */
typedef bool (*send_line_t)(const char *line);

/* Outputs, faults, state and settings that differ from last, or all of them. After
 * false, call it again later with the same last and all: it starts from the first
 * line again. The very first call needs all = true, because last is still empty. */
bool messages_changes(const report_t *now, const report_t *last, bool all, send_line_t send);
bool messages_sensors(const report_t *now, send_line_t send);
bool messages_heartbeat(const report_t *now, send_line_t send);

#endif /* MESSAGES_H */
