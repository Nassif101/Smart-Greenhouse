/*
 * Lesson 12: Link, storage and watchdog
 *
 * Goal:
 *   See what survives a reset, and what survives a power cut.
 *       tio -b 115200 /dev/cu.usbmodem*
 *
 * Wiring:
 *   For "l": a jumper wire from PD5 to PD6. The STM32 then hears itself.
 *
 * Keys:
 *   s  save the counter to flash
 *   r  save it 1000 times in a row, which takes a few seconds
 *   h  hang, so that the watchdog restarts the STM32 after 2 s
 *   l  send a line on the ESP32 link and print what comes back
 *
 * Try:
 *   Press the reset button, then pull the USB plug. Compare the two counters.
 *   Press h twice in a row, then the reset button. The last reset must be UNEXPECTED,
 *   UNEXPECTED, normal.
 *   Pull the plug while r is running, about ten times. It must always start again with
 *   one of the last two numbers. Only if you hit the erase, which happens once every 1024
 *   saves and takes a second, may the number be gone.
 */
#include <stdint.h>
#include <stdio.h>

#include "board_clock.h"
#include "board_time.h"
#include "board_uart.h"
#include "serial.h"
#include "storage.h"
#include "watchdog.h"

static void save_next(uint32_t *saves)
{
    (*saves)++;
    uint32_t start = board_millis();
    bool ok = storage_save(saves, sizeof *saves);
    printf("Save %lu: %s, %lu ms\n", (unsigned long)*saves, ok ? "ok" : "FAILED",
           (unsigned long)(board_millis() - start));
}

int main(void)
{
    board_clock_init_400mhz();
    board_time_init();
    board_uart_init(115200U);
    serial_init();

    uint32_t starts = 0U;       /* in the backup registers */
    uint32_t saves = 0U;        /* in flash */
    bool backup_ok = storage_backup_load(&starts, sizeof starts);
    bool unexpected = watchdog_unexpected_reset(backup_ok);
    storage_result_t result = storage_load(&saves, sizeof saves);
    starts++;
    storage_backup_save(&starts, sizeof starts);

    printf("\n=== Lesson 12: link, storage, watchdog ===\n");
    printf("Last reset: %s\n", unexpected ? "UNEXPECTED (watchdog or supply dip)" : "normal");
    printf("Starts since power-on: %lu\n", (unsigned long)starts);
    printf("Saves: %lu (flash is %s)\n", (unsigned long)saves,
           result == STORAGE_OK ? "ok" : result == STORAGE_EMPTY ? "empty" : "bad");

    watchdog_start();
    for (;;) {
        watchdog_feed();

        char ch;
        if (serial_read(&ch)) {
            printf("%c", ch);
        }
        if (!board_uart_try_getc(&ch)) {
            continue;
        }
        if (ch == 's') {
            save_next(&saves);
        } else if (ch == 'r') {
            for (int i = 0; i < 1000; i++) {
                watchdog_feed();
                save_next(&saves);
            }
        } else if (ch == 'h') {
            printf("Hanging. Goodbye.\n");
            for (;;) {
            }
        } else if (ch == 'l') {
            printf("Sent, and received: ");
            (void)serial_write_line("hello from PD5");
        }
    }
}
