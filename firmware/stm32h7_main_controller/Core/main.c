/*
 * Smart Greenhouse Main Controller (STM32H743ZIT6 + FreeRTOS)
 *
 * FreeRTOS task layout:
 *   - control_task   (prio 3, 100 ms): runs the greenhouse state machine & safety checks
 *   - sensor_task    (prio 2, 1000 ms): polls local I2C/ADC sensors & RS485 Modbus nodes
 *   - comm_task      (prio 2, 20 ms): reads UART JSON-lines commands from ESP32 / PC
 *   - heartbeat_task (prio 1, 2000 ms): blinks LD1 Green and emits system heartbeat JSON
 */
#include "FreeRTOS.h"
#include "task.h"

#include "board_clock.h"
#include "board_uart.h"
#include "command_parser.h"
#include "greenhouse_controller.h"
#include "logger.h"
#include "nucleo_h743zi2.h"
#include "safety_manager.h"

static void control_task(void *arg)
{
    (void)arg;
    TickType_t last_wake = xTaskGetTickCount();

    for (;;) {
        gh_controller_step((uint32_t)xTaskGetTickCount());
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(100U));
    }
}

static void sensor_task(void *arg)
{
    (void)arg;
    TickType_t last_wake = xTaskGetTickCount();

    for (;;) {
        /* TODO (Phase 1): read SHT41 (I2C), VEML7700 (I2C), SEN0193 (ADC),
         * and Modbus RTU over RS485. */
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(1000U));
    }
}

static void comm_task(void *arg)
{
    (void)arg;
    char ch = 0;

    for (;;) {
        while (board_uart_try_getc(&ch)) {
            command_parser_feed_char(ch);
        }
        vTaskDelay(pdMS_TO_TICKS(20U));
    }
}

static void heartbeat_task(void *arg)
{
    (void)arg;
    TickType_t last_wake = xTaskGetTickCount();

    for (;;) {
        led_toggle(LD1_GREEN_PORT, LD1_GREEN_PIN);
        gh_log_printf("{\"type\":\"heartbeat\",\"state\":\"%s\",\"faults\":%lu,\"uptime_ms\":%lu,\"free_heap\":%u}\n",
                      gh_state_to_str(gh_controller_get_state()),
                      (unsigned long)safety_manager_get_faults(),
                      (unsigned long)xTaskGetTickCount(),
                      (unsigned int)xPortGetFreeHeapSize());
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(2000U));
    }
}

int main(void)
{
    board_clock_init_400mhz();
    nucleo_leds_init();
    board_uart_init(115200U);

    gh_log_init();
    gh_controller_init();

    gh_log_json("{\"type\":\"boot\",\"target\":\"stm32h743zi\",\"sysclk_mhz\":400}");

    xTaskCreate(control_task,   "control",   512, NULL, 3, NULL);
    xTaskCreate(sensor_task,    "sensors",   512, NULL, 2, NULL);
    xTaskCreate(comm_task,      "comm",      512, NULL, 2, NULL);
    xTaskCreate(heartbeat_task, "heartbeat", 512, NULL, 1, NULL);

    vTaskStartScheduler();

    for (;;) {
    }
}
