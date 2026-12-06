/*
 * Lesson 04: Bare-Metal UART (USART3 ST-LINK VCP) & printf()
 *
 * Goal:
 *   Talk to your Mac over USB serial (115200 8N1) using register-level USART3
 *   on PD8/PD9. Connect with:
 *       tio -b 115200 /dev/cu.usbmodem*
 *   Type '1', '2', or '3' to toggle LD1/LD2/LD3, or '?' for status.
 *
 * Why this matters for the Smart Greenhouse:
 *   The STM32H7 <-> ESP32 communication board uses JSON-lines over UART.
 */
#include <stdio.h>

#include "board_clock.h"
#include "board_time.h"
#include "board_uart.h"
#include "nucleo_h743zi2.h"

static void print_help(void)
{
    printf("\n=== Lesson 04: USART3 VCP Console ===\n");
    printf("Keys: [1] toggle LD1 Green | [2] LD2 Yellow | [3] LD3 Red | [?] status\n");
}

int main(void)
{
    board_clock_init_400mhz();
    nucleo_leds_init();
    board_time_init();
    board_uart_init(115200U);

    print_help();

    char ch = 0;
    for (;;) {
        if (board_uart_try_getc(&ch)) {
            switch (ch) {
            case '1':
                led_toggle(LD1_GREEN_PORT, LD1_GREEN_PIN);
                printf("{\"type\":\"actuator\",\"name\":\"ld1\",\"toggled\":true}\n");
                break;
            case '2':
                led_toggle(LD2_YELLOW_PORT, LD2_YELLOW_PIN);
                printf("{\"type\":\"actuator\",\"name\":\"ld2\",\"toggled\":true}\n");
                break;
            case '3':
                led_toggle(LD3_RED_PORT, LD3_RED_PIN);
                printf("{\"type\":\"actuator\",\"name\":\"ld3\",\"toggled\":true}\n");
                break;
            case '?':
                printf("{\"type\":\"status\",\"uptime_ms\":%lu,\"sysclk_hz\":%lu}\n",
                       (unsigned long)board_millis(),
                       (unsigned long)SystemCoreClock);
                break;
            default:
                print_help();
                break;
            }
        }
    }
}
