/*
 * serial.c - USART with interrupts and two ring buffers.
 *
 * A ring buffer has two positions. The writer moves "in" forward, the reader moves
 * "out" forward, and both start again at 0 after the end. Equal means empty. Each
 * position is changed by only one side, so no lock is needed between them.
 */
#include "serial.h"

#include <stdint.h>
#include <string.h>

#include "board_clock.h"
#include "board_pins.h"
#include "stm32h7xx.h"

#if LINK_ON_USB
#define UART              USART3
#define UART_CLOCK        RCC_APB1LENR_USART3EN
#define UART_IRQ          USART3_IRQn
#define UART_IRQ_HANDLER  USART3_IRQHandler
#define TX_PIN            8U        /* PD8 and PD9 go to the ST-LINK */
#define RX_PIN            9U
#else
#define UART              USART2
#define UART_CLOCK        RCC_APB1LENR_USART2EN
#define UART_IRQ          USART2_IRQn
#define UART_IRQ_HANDLER  USART2_IRQHandler
#define TX_PIN            LINK_TX_PIN
#define RX_PIN            LINK_RX_PIN
#endif

#define BAUD_RATE   115200U
#define RX_SIZE     512U            /* powers of 2, so that "% SIZE" is fast */
#define TX_SIZE     SERIAL_TX_SIZE

#define RX_ERRORS   (USART_ISR_ORE | USART_ISR_NE | USART_ISR_FE)   /* overrun, noise, framing */

static volatile char rx[RX_SIZE], tx[TX_SIZE];
static volatile uint32_t rx_in, rx_out, tx_in, tx_out;

static void set_pin_af7(uint32_t pin)
{
    volatile uint32_t *af = &LINK_PORT->AFR[pin / 8U];
    uint32_t shift = (pin % 8U) * 4U;
    *af = (*af & ~(0xFUL << shift)) | (7UL << shift);
    LINK_PORT->MODER = (LINK_PORT->MODER & ~(3UL << (pin * 2U))) | (2UL << (pin * 2U));
}

/* RM0433, "Universal synchronous/asynchronous receiver transmitter (USART/UART)". */
void serial_init(void)
{
    RCC->AHB4ENR |= RCC_AHB4ENR_GPIODEN;
    RCC->APB1LENR |= UART_CLOCK;
    (void)RCC->APB1LENR;

    /* Pull-up on the receive pin: a line that is not connected must read as idle. */
    LINK_PORT->PUPDR = (LINK_PORT->PUPDR & ~(3UL << (RX_PIN * 2U))) | (1UL << (RX_PIN * 2U));
    set_pin_af7(TX_PIN);
    set_pin_af7(RX_PIN);

    UART->CR1 = 0U;
    UART->BRR = (board_clock_get_pclk1_hz() + BAUD_RATE / 2U) / BAUD_RATE;
    UART->CR1 = USART_CR1_TE | USART_CR1_RE | USART_CR1_RXNEIE_RXFNEIE | USART_CR1_UE;

    NVIC_SetPriority(UART_IRQ, 6U);
    NVIC_EnableIRQ(UART_IRQ);
}

/* Runs for every received character, and whenever the transmitter can take one.
 *
 * If a digit is lost, 600 becomes 60, and the line is still valid JSON. So when a
 * character is lost or damaged, a newline takes the place of the next one stored. That
 * cuts the line into two pieces, and neither of them is valid. */
void UART_IRQ_HANDLER(void)
{
    static bool damaged = false;
    uint32_t status = UART->ISR;

    if ((status & RX_ERRORS) != 0U) {
        UART->ICR = status & RX_ERRORS; /* each clear bit has the place of its error flag */
        damaged = true;
    }

    if ((status & USART_ISR_RXNE_RXFNE) != 0U) {
        char ch = (char)UART->RDR;
        uint32_t next = (rx_in + 1U) % RX_SIZE;
        if (next == rx_out) {
            damaged = true;             /* full: this character is lost */
        } else {
            rx[rx_in] = damaged ? '\n' : ch;
            rx_in = next;
            damaged = false;
        }
    }

    if ((UART->CR1 & USART_CR1_TXEIE_TXFNFIE) != 0U && (status & USART_ISR_TXE_TXFNF) != 0U) {
        if (tx_out != tx_in) {
            UART->TDR = (uint8_t)tx[tx_out];
            tx_out = (tx_out + 1U) % TX_SIZE;
        } else {
            UART->CR1 &= ~USART_CR1_TXEIE_TXFNFIE;      /* nothing left to send */
        }
    }
}

bool serial_read(char *ch)
{
    if (rx_out == rx_in) {
        return false;
    }
    *ch = rx[rx_out];
    rx_out = (rx_out + 1U) % RX_SIZE;
    return true;
}

bool serial_write_line(const char *line)
{
    size_t len = strlen(line);
    uint32_t used = (tx_in - tx_out) % TX_SIZE;
    if (len + 1U > TX_SIZE - 1U - used) {
        return false;
    }

    uint32_t in = tx_in;
    for (size_t i = 0U; i < len; i++) {
        tx[in] = line[i];
        in = (in + 1U) % TX_SIZE;
    }
    tx[in] = '\n';
    tx_in = (in + 1U) % TX_SIZE;        /* only now can the interrupt see the line */

    UART->CR1 |= USART_CR1_TXEIE_TXFNFIE;
    return true;
}

bool serial_idle(void)
{
    return tx_out == tx_in;
}
