/*
 * Lesson 08: FreeRTOS Queues & ISR-to-Task Synchronisation
 *
 * Goal:
 *   Demonstrate the core architecture pattern used in the Smart Greenhouse:
 *     1. Button B1 (PC13) EXTI ISR wakes button_task via xTaskNotifyFromISR().
 *     2. button_task debounces and sends a structured event to an event queue.
 *     3. A periodic sensor_sim_task also posts simulated readings to the queue.
 *     4. controller_task blocks on the queue, updates LEDs, and prints JSON-lines.
 *
 * Critical Cortex-M7 + FreeRTOS rule:
 *   Any ISR calling *FromISR() MUST have NVIC priority >=
 *   configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY (5). Here we use priority 6.
 */
#include <stdio.h>

#include "FreeRTOS.h"
#include "queue.h"
#include "task.h"

#include "board_clock.h"
#include "board_uart.h"
#include "nucleo_h743zi2.h"
#include "stm32h7xx.h"

typedef enum {
    EVT_BUTTON_PRESSED,
    EVT_SENSOR_TICK
} event_type_t;

typedef struct {
    event_type_t type;
    uint32_t     tick_ms;
    int32_t      value;
} app_event_t;

static QueueHandle_t s_event_queue = NULL;
static TaskHandle_t  s_button_task = NULL;

static void button_exti_init(void)
{
    RCC->AHB4ENR |= RCC_AHB4ENR_GPIOCEN;
    RCC->APB4ENR |= RCC_APB4ENR_SYSCFGEN;
    (void)RCC->APB4ENR;

    GPIOC->MODER &= ~(3UL << (USER_BTN_PIN * 2U));
    SYSCFG->EXTICR[3] = (SYSCFG->EXTICR[3] & ~SYSCFG_EXTICR4_EXTI13) |
                        SYSCFG_EXTICR4_EXTI13_PC;

    EXTI->RTSR1   |= (1UL << USER_BTN_PIN);
    EXTI->FTSR1   &= ~(1UL << USER_BTN_PIN);
    EXTI_D1->IMR1 |= (1UL << USER_BTN_PIN);

    /* Priority 6 is numerically >= configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY (5). */
    NVIC_SetPriority(EXTI15_10_IRQn, 6U);
    NVIC_EnableIRQ(EXTI15_10_IRQn);
}

void EXTI15_10_IRQHandler(void)
{
    if ((EXTI_D1->PR1 & (1UL << USER_BTN_PIN)) != 0U) {
        EXTI_D1->PR1 = (1UL << USER_BTN_PIN);

        BaseType_t higher_prio_woken = pdFALSE;
        if (s_button_task != NULL) {
            vTaskNotifyGiveFromISR(s_button_task, &higher_prio_woken);
        }
        portYIELD_FROM_ISR(higher_prio_woken);
    }
}

static void button_task(void *arg)
{
    (void)arg;
    uint32_t press_count = 0U;

    for (;;) {
        /* Sleep with 0% CPU usage until the EXTI ISR notifies us. */
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

        /* Simple 50 ms debounce delay in task context (never delay in an ISR!). */
        vTaskDelay(pdMS_TO_TICKS(50U));
        if ((GPIOC->IDR & (1UL << USER_BTN_PIN)) != 0U) {
            press_count++;
            app_event_t evt = {
                .type    = EVT_BUTTON_PRESSED,
                .tick_ms = (uint32_t)xTaskGetTickCount(),
                .value   = (int32_t)press_count,
            };
            xQueueSend(s_event_queue, &evt, pdMS_TO_TICKS(10U));
        }
    }
}

static void sensor_sim_task(void *arg)
{
    (void)arg;
    int32_t temp_deci_c = 235; /* 23.5 C */
    TickType_t last_wake = xTaskGetTickCount();

    for (;;) {
        app_event_t evt = {
            .type    = EVT_SENSOR_TICK,
            .tick_ms = (uint32_t)xTaskGetTickCount(),
            .value   = temp_deci_c,
        };
        xQueueSend(s_event_queue, &evt, pdMS_TO_TICKS(10U));

        temp_deci_c = (temp_deci_c >= 260) ? 235 : (temp_deci_c + 5);
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(2000U));
    }
}

static void controller_task(void *arg)
{
    (void)arg;
    app_event_t evt;

    for (;;) {
        if (xQueueReceive(s_event_queue, &evt, portMAX_DELAY) == pdPASS) {
            if (evt.type == EVT_BUTTON_PRESSED) {
                led_toggle(LD2_YELLOW_PORT, LD2_YELLOW_PIN);
                printf("{\"type\":\"event\",\"name\":\"button_b1\",\"count\":%ld,\"t_ms\":%lu}\n",
                       (long)evt.value, (unsigned long)evt.tick_ms);
            } else if (evt.type == EVT_SENSOR_TICK) {
                led_toggle(LD1_GREEN_PORT, LD1_GREEN_PIN);
                printf("{\"type\":\"sensor\",\"name\":\"air_temp_sim\",\"value\":%ld.%ld,\"unit\":\"C\"}\n",
                       (long)(evt.value / 10), (long)(evt.value % 10));
            }
        }
    }
}

int main(void)
{
    board_clock_init_400mhz();
    nucleo_leds_init();
    board_uart_init(115200U);

    printf("\n=== Lesson 08: FreeRTOS Queues & ISR Notifications ===\n");
    printf("Press User Button B1 (blue) to send events into the controller queue.\n");

    s_event_queue = xQueueCreate(16, sizeof(app_event_t));
    configASSERT(s_event_queue != NULL);

    xTaskCreate(button_task,     "button",     256, NULL, 3, &s_button_task);
    xTaskCreate(sensor_sim_task, "sensor_sim", 256, NULL, 2, NULL);
    xTaskCreate(controller_task, "controller", 512, NULL, 2, NULL);

    /* Enable EXTI only after s_button_task handle is valid. */
    button_exti_init();

    vTaskStartScheduler();
    for (;;) {
    }
}
