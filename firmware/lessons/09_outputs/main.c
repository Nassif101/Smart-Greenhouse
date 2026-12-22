/*
 * Lesson 09: The greenhouse outputs
 *
 * Goal:
 *   Drive the real outputs driver from the keyboard, one output at a time.
 *       tio -b 115200 /dev/cu.usbmodem*
 *
 * Safety:
 *   Start with an LED (with resistor) or a meter on each pin.
 *   Connect the pump, strips and fan only after every line below behaves, and
 *   only with a pull-down resistor on each driver input. Until outputs_init()
 *   has run, nothing else holds the loads off.
 *   Unplug the pump before using breakpoints: a paused program leaves it on.
 *
 *   LED 1 = PC6   LED 2 = PC7   Fan = PD12   Pump = PD13
 */
#include <stdio.h>

#include "board_clock.h"
#include "board_time.h"
#include "board_uart.h"
#include "outputs.h"

/* Moves to the next of 0, 25, 50, 100 % and returns it. */
static float next_step(int *index)
{
    static const float steps[] = {0.0f, 25.0f, 50.0f, 100.0f};
    *index = (*index + 1) % 4;
    return steps[*index];
}

int main(void)
{
    int led1 = 0, led2 = 0, fan = 0;
    float percent;
    char key;

    board_clock_init_400mhz();
    outputs_init();
    board_time_init();
    board_uart_init(115200U);

    printf("\n=== Lesson 09: outputs ===\n");
    printf("[1] LED 1  [2] LED 2  [f] fan  [p] pump for 1 s  [0] all off\n");

    for (;;) {
        if (!board_uart_try_getc(&key)) {
            continue;
        }
        switch (key) {
        case '1':
            percent = next_step(&led1);
            outputs_led(0, percent);
            printf("LED 1: %d %%\n", (int)percent);
            break;
        case '2':
            percent = next_step(&led2);
            outputs_led(1, percent);
            printf("LED 2: %d %%\n", (int)percent);
            break;
        case 'f':
            percent = next_step(&fan);
            outputs_fan(percent);
            printf("Fan: %d %%\n", (int)percent);
            break;
        case 'p':
            printf("Pump: on\n");
            outputs_pump(true);
            board_delay_ms(1000U);
            outputs_pump(false);
            printf("Pump: off\n");
            break;
        case '0':
            led1 = led2 = fan = 0;
            outputs_all_off();
            printf("All off\n");
            break;
        default:
            break;
        }
    }
}
