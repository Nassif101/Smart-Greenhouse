/*
 * link.c - UART2, with ESP-IDF's driver. Compare it with the STM32's serial.c: the driver
 * contains the same two ring buffers and the same interrupt.
 */
#include "link.h"

#include <stdbool.h>
#include <stdio.h>

#include "bridge.h"
#include "driver/gpio.h"
#include "driver/uart.h"
#include "esp_check.h"

#define LINK_UART UART_NUM_2
#define TX_PIN    32        /* extension pin 13, to the STM32's PD6 */
#define RX_PIN    16        /* extension pin 11, from the STM32's PD5 */

static QueueHandle_t events;

void link_start(void)
{
    const uart_config_t config = {
        .baud_rate = 115200,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };
    /* 8 KB and 64 events: more than two full reports, in case publishing is slow. */
    ESP_ERROR_CHECK(uart_driver_install(LINK_UART, 8192, 1024, 64, &events, 0));
    ESP_ERROR_CHECK(uart_param_config(LINK_UART, &config));
    ESP_ERROR_CHECK(uart_set_pin(LINK_UART, TX_PIN, RX_PIN, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));
    /* Keeps the pin quiet while the STM32 is off or not connected. */
    ESP_ERROR_CHECK(gpio_set_pull_mode(RX_PIN, GPIO_PULLUP_ONLY));
}

/* The driver reports each problem with the received characters as an event. It does not say
 * which character it was, only that it is one of those received so far. */
static bool receive_error(void)
{
    uart_event_t event;
    bool error = false;
    while (xQueueReceive(events, &event, 0) == pdTRUE) {
        error = error || event.type != UART_DATA;
    }
    return error;
}

const char *link_read_line(void)
{
    static char line[LINE_SIZE];
    static size_t len = 0;
    char ch;

    while (uart_read_bytes(LINK_UART, &ch, 1, pdMS_TO_TICKS(20)) == 1) {
        if (ch != '\n') {
            if (len < sizeof line) {
                line[len++] = ch;
            }
            continue;
        }
        if (receive_error()) {
            uart_flush_input(LINK_UART);    /* leave out everything received so far */
            len = sizeof line;              /* and the rest of the line that this cut */
            continue;
        }
        bool good = len < sizeof line;      /* full: too long, or cut */
        if (good) {
            line[len] = '\0';
        }
        len = 0;
        if (good) {
            return line;
        }
    }
    return NULL;
}

void link_write_line(const char *line)
{
    /* In one piece, so that lines from two tasks cannot mix. */
    char out[LINE_SIZE + 1];
    int len = snprintf(out, sizeof out, "%s\n", line);
    uart_write_bytes(LINK_UART, out, len);
}
