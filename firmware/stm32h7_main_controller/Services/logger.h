/*
 * logger.h - Thread-safe UART JSON-lines logger for FreeRTOS tasks.
 */
#ifndef GH_LOGGER_H
#define GH_LOGGER_H

void gh_log_init(void);
void gh_log_json(const char *json_line);
void gh_log_printf(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

#endif /* GH_LOGGER_H */
