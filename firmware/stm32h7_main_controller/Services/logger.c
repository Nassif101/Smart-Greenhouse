/*
 * logger.c - Mutex-protected UART output so FreeRTOS tasks never interleave lines.
 */
#include "logger.h"

#include <stdarg.h>
#include <stdio.h>

#include "FreeRTOS.h"
#include "semphr.h"

#include "board_uart.h"

static SemaphoreHandle_t s_uart_mutex = NULL;

void gh_log_init(void)
{
    s_uart_mutex = xSemaphoreCreateMutex();
}

void gh_log_json(const char *json_line)
{
    if (s_uart_mutex != NULL && xTaskGetSchedulerState() == taskSCHEDULER_RUNNING) {
        if (xSemaphoreTake(s_uart_mutex, pdMS_TO_TICKS(50U)) == pdTRUE) {
            board_uart_puts(json_line);
            board_uart_puts("\n");
            xSemaphoreGive(s_uart_mutex);
        }
    } else {
        board_uart_puts(json_line);
        board_uart_puts("\n");
    }
}

void gh_log_printf(const char *fmt, ...)
{
    char buf[192];
    va_list args;
    va_start(args, fmt);
    int n = vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);

    if (n <= 0) {
        return;
    }

    if (s_uart_mutex != NULL && xTaskGetSchedulerState() == taskSCHEDULER_RUNNING) {
        if (xSemaphoreTake(s_uart_mutex, pdMS_TO_TICKS(50U)) == pdTRUE) {
            board_uart_puts(buf);
            xSemaphoreGive(s_uart_mutex);
        }
    } else {
        board_uart_puts(buf);
    }
}
