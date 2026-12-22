/*
 * freertos_hooks.c - Weak default implementations of FreeRTOS safety hooks.
 *
 * Applications can override these to log or blink an error pattern; by default
 * they halt in a debugger-friendly infinite loop with interrupts disabled.
 */
#include "FreeRTOS.h"
#include "task.h"

__attribute__((weak)) void vApplicationStackOverflowHook(TaskHandle_t xTask, char *pcTaskName)
{
    (void)xTask;
    (void)pcTaskName;
    taskDISABLE_INTERRUPTS();
    for (;;) {
    }
}

/* Our own hook: configASSERT calls it when FreeRTOS is used in a wrong way. */
__attribute__((weak)) void vApplicationAssertHook(void)
{
    taskDISABLE_INTERRUPTS();
    for (;;) {
    }
}

__attribute__((weak)) void vApplicationMallocFailedHook(void)
{
    taskDISABLE_INTERRUPTS();
    for (;;) {
    }
}
