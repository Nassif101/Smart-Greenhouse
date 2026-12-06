/*
 * board_uart.c - Register-level USART3 (PD8 TX / PD9 RX, AF7) for VCP output.
 */
#include "board_uart.h"

#include "board_clock.h"
#include "nucleo_h743zi2.h"
#include "stm32h7xx.h"

void board_uart_init(uint32_t baudrate)
{
    /* 1. Enable clocks for GPIOD (AHB4) and USART3 (APB1L). */
    RCC->AHB4ENR  |= RCC_AHB4ENR_GPIODEN;
    RCC->APB1LENR |= RCC_APB1LENR_USART3EN;
    (void)RCC->APB1LENR;

    /* 2. Configure PD8 (TX) and PD9 (RX) as Alternate Function 7 (USART3). */
    GPIOD->MODER = (GPIOD->MODER & ~((3UL << (VCP_TX_PIN * 2U)) | (3UL << (VCP_RX_PIN * 2U)))) |
                   (2UL << (VCP_TX_PIN * 2U)) | (2UL << (VCP_RX_PIN * 2U));

    GPIOD->OSPEEDR |= (2UL << (VCP_TX_PIN * 2U)) | (2UL << (VCP_RX_PIN * 2U)); /* high speed */

    /* Pins 8 and 9 are in AFR[1] (bit positions 0..3 and 4..7). */
    GPIOD->AFR[1] = (GPIOD->AFR[1] & ~((0xFUL << 0U) | (0xFUL << 4U))) |
                    ((uint32_t)VCP_AF << 0U) | ((uint32_t)VCP_AF << 4U);

    /* 3. Configure USART3: 8N1, oversampling by 16, computed from current PCLK1. */
    VCP_USART->CR1 = 0U;
    VCP_USART->CR2 = 0U;
    VCP_USART->CR3 = 0U;

    uint32_t pclk1 = board_clock_get_pclk1_hz();
    VCP_USART->BRR = (pclk1 + (baudrate / 2U)) / baudrate;

    /* Enable transmitter, receiver, and peripheral. */
    VCP_USART->CR1 = USART_CR1_TE | USART_CR1_RE | USART_CR1_UE;
}

void board_uart_putc(char c)
{
    while ((VCP_USART->ISR & USART_ISR_TXE_TXFNF) == 0U) {
    }
    VCP_USART->TDR = (uint8_t)c;
}

void board_uart_puts(const char *s)
{
    while (*s != '\0') {
        if (*s == '\n') {
            board_uart_putc('\r');
        }
        board_uart_putc(*s++);
    }
}

void board_uart_write(const uint8_t *data, size_t len)
{
    for (size_t i = 0U; i < len; i++) {
        board_uart_putc((char)data[i]);
    }
}

bool board_uart_try_getc(char *out)
{
    /* Clear overrun error if one occurred while we weren't reading. */
    if ((VCP_USART->ISR & USART_ISR_ORE) != 0U) {
        VCP_USART->ICR = USART_ICR_ORECF;
    }
    if ((VCP_USART->ISR & USART_ISR_RXNE_RXFNE) == 0U) {
        return false;
    }
    *out = (char)(VCP_USART->RDR & 0xFFU);
    return true;
}

/* Override newlib's weak _write() so printf() goes out over USART3 VCP. */
int _write(int file, char *ptr, int len)
{
    (void)file;
    for (int i = 0; i < len; i++) {
        if (ptr[i] == '\n') {
            board_uart_putc('\r');
        }
        board_uart_putc(ptr[i]);
    }
    return len;
}
