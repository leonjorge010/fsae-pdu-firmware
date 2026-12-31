/*
 * harness_uart.c - read-only harness console. See harness_uart.h.
 *
 * Same scheme as debug_uart.c, with its own buffer, so a full or stuck
 * buffer on one port never costs the other port a line.
 */
#include "harness_uart.h"

#if HARNESS_UART_ENABLE

#include "main.h"

static uint8_t tx_buf[HARNESS_UART_BUFFER_SIZE];
static volatile uint32_t tx_head;   /* written by harness_uart_write */
static volatile uint32_t tx_tail;   /* written by the IRQ */

_Static_assert((HARNESS_UART_BUFFER_SIZE & (HARNESS_UART_BUFFER_SIZE - 1u)) == 0u,
               "power of two, so the free-running indexes stay valid when they wrap");

void harness_uart_write(const char *line, int len)
{
    if (len <= 0) {
        return;
    }

    const uint32_t used = tx_head - tx_tail;
    if ((uint32_t)len > HARNESS_UART_BUFFER_SIZE - used) {
        return;   /* no room: drop the whole line rather than block */
    }

    uint32_t head = tx_head;
    for (int i = 0; i < len; i++) {
        tx_buf[head % HARNESS_UART_BUFFER_SIZE] = (uint8_t)line[i];
        head++;
    }

    /* The IRQ also modifies CR1, so publish the head and arm TXE together. */
    __disable_irq();
    tx_head = head;
    __HAL_UART_ENABLE_IT(&huart_harness, UART_IT_TXE);
    __enable_irq();
}

void harness_uart_irq_handler(void)
{
    USART_TypeDef *uart = huart_harness.Instance;

    if ((uart->ISR & USART_ISR_TXE_TXFNF) != 0u &&
        (uart->CR1 & USART_CR1_TXEIE_TXFNFIE) != 0u) {
        if (tx_tail != tx_head) {
            uart->TDR = tx_buf[tx_tail % HARNESS_UART_BUFFER_SIZE];
            tx_tail = tx_tail + 1u;
        } else {
            __HAL_UART_DISABLE_IT(&huart_harness, UART_IT_TXE);
        }
    }

    /* The receiver is off (RE = 0), so these cannot set. Cleared anyway, so
     * none can latch if a regenerated CubeMX project turns RX on. */
    uart->ICR = USART_ICR_ORECF | USART_ICR_FECF | USART_ICR_NECF | USART_ICR_PECF;
}

#endif /* HARNESS_UART_ENABLE */
