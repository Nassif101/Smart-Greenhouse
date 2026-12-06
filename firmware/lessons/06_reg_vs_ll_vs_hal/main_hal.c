/*
 * Lesson 06 (Variant C): ST Hardware Abstraction Layer (HAL)
 *
 * Compare with main_reg.c and main_ll.c:
 *   HAL provides portable, high-level APIs with timeout/error handling and
 *   DMA/IT state machines, at the cost of larger code size and more indirection.
 *
 * Note on SysTick:
 *   HAL_Init() configures SysTick for 1 ms and HAL_Delay() / HAL_UART_Transmit()
 *   depend on SysTick_Handler() calling HAL_IncTick().
 *   When combining HAL with FreeRTOS later, move HAL's tick to a spare timer
 *   (e.g. TIM6) so FreeRTOS can own SysTick.
 */
#include <stdint.h>

#include "stm32h7xx_hal.h"

void SysTick_Handler(void)
{
    HAL_IncTick();
}

int main(void)
{
    HAL_Init();

    /* Clocks */
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_GPIOD_CLK_ENABLE();
    __HAL_RCC_USART3_CLK_ENABLE();

    /* PB0 -> output */
    GPIO_InitTypeDef gpio = {0};
    gpio.Pin   = GPIO_PIN_0;
    gpio.Mode  = GPIO_MODE_OUTPUT_PP;
    gpio.Pull  = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOB, &gpio);

    /* PD8 -> AF7 (USART3_TX) */
    gpio.Pin       = GPIO_PIN_8;
    gpio.Mode      = GPIO_MODE_AF_PP;
    gpio.Pull      = GPIO_NOPULL;
    gpio.Speed     = GPIO_SPEED_FREQ_HIGH;
    gpio.Alternate = GPIO_AF7_USART3;
    HAL_GPIO_Init(GPIOD, &gpio);

    /* USART3: 115200 8N1 */
    UART_HandleTypeDef huart3 = {0};
    huart3.Instance          = USART3;
    huart3.Init.BaudRate     = 115200U;
    huart3.Init.WordLength   = UART_WORDLENGTH_8B;
    huart3.Init.StopBits     = UART_STOPBITS_1;
    huart3.Init.Parity       = UART_PARITY_NONE;
    huart3.Init.Mode         = UART_MODE_TX;
    huart3.Init.HwFlowCtl    = UART_HWCONTROL_NONE;
    huart3.Init.OverSampling = UART_OVERSAMPLING_16;
    HAL_UART_Init(&huart3);

    static const uint8_t msg[] = "[HAL] LD1 toggled\r\n";

    for (;;) {
        HAL_GPIO_TogglePin(GPIOB, GPIO_PIN_0);
        HAL_UART_Transmit(&huart3, msg, sizeof(msg) - 1U, 100U);
        HAL_Delay(500U);
    }
}
