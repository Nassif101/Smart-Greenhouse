/*
 * Lesson 07: FreeRTOS Multi-Tasking Blinky
 *
 * Goal:
 *   Run four independent FreeRTOS tasks on the STM32H743:
 *     - green_task  : toggles LD1 Green every 250 ms
 *     - yellow_task : toggles LD2 Yellow every 500 ms
 *     - red_task    : toggles LD3 Red every 1000 ms
 *     - status_task : prints tick count and free heap/stack over USART3 every 2 s
 *
 * Concepts covered:
 *   1. xTaskCreate() and vTaskStartScheduler().
 *   2. Exact periodic timing with vTaskDelayUntil() (no drift).
 *   3. Monitoring stack headroom with uxTaskGetStackHighWaterMark().
 *
 * Note: FreeRTOS owns SysTick_Handler, PendSV_Handler, and SVC_Handler
 * (mapped via FreeRTOSConfig.h), so this target does NOT link stm32h7_time.
 */
#include <stdio.h>

#include "FreeRTOS.h"
#include "task.h"

#include "board_clock.h"
#include "board_uart.h"
#include "nucleo_h743zi2.h"

typedef struct {
    GPIO_TypeDef *port;
    uint32_t      pin;
    uint32_t      period_ms;
} led_task_cfg_t;

static const led_task_cfg_t k_green_cfg  = {LD1_GREEN_PORT,  LD1_GREEN_PIN,  250U};
static const led_task_cfg_t k_yellow_cfg = {LD2_YELLOW_PORT, LD2_YELLOW_PIN, 500U};
static const led_task_cfg_t k_red_cfg    = {LD3_RED_PORT,    LD3_RED_PIN,   1000U};

static void led_blink_task(void *arg)
{
    const led_task_cfg_t *cfg = (const led_task_cfg_t *)arg;
    TickType_t last_wake = xTaskGetTickCount();

    for (;;) {
        led_toggle(cfg->port, cfg->pin);
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(cfg->period_ms));
    }
}

static void status_task(void *arg)
{
    (void)arg;
    TickType_t last_wake = xTaskGetTickCount();

    for (;;) {
        printf("[FreeRTOS] tick=%lu ms | free_heap=%u B | status_stack_hwm=%lu words\n",
               (unsigned long)xTaskGetTickCount(),
               (unsigned int)xPortGetFreeHeapSize(),
               (unsigned long)uxTaskGetStackHighWaterMark(NULL));
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(2000U));
    }
}

int main(void)
{
    board_clock_init_400mhz();
    nucleo_leds_init();
    board_uart_init(115200U);

    printf("\n=== Lesson 07: FreeRTOS Multi-Tasking ===\n");

    xTaskCreate(led_blink_task, "ld1_green",  256, (void *)&k_green_cfg,  2, NULL);
    xTaskCreate(led_blink_task, "ld2_yellow", 256, (void *)&k_yellow_cfg, 2, NULL);
    xTaskCreate(led_blink_task, "ld3_red",    256, (void *)&k_red_cfg,    2, NULL);
    xTaskCreate(status_task,    "status",     512, NULL,                  1, NULL);

    vTaskStartScheduler();

    /* Should never be reached unless FreeRTOS ran out of heap. */
    for (;;) {
    }
}
