/*
 * debug_uart.c - non-blocking debug output. See debug_uart.h.
 */
#include "debug_uart.h"

#if DEBUG_PRINT_ENABLE

#include <stdarg.h>
#include <stdio.h>

#include "harness_uart.h"
#include "main.h"

#if DEBUG_UART_ENABLE
static uint8_t tx_buf[DEBUG_UART_BUFFER_SIZE];
static volatile uint32_t tx_head;   /* written by debug_uart_write */
static volatile uint32_t tx_tail;   /* written by the IRQ */

static void debug_uart_write(const char *line, int n)
{
    const uint32_t used = tx_head - tx_tail;
    if ((uint32_t)n > DEBUG_UART_BUFFER_SIZE - used) {
        return;   /* no room: drop the whole line rather than block */
    }

    uint32_t head = tx_head;
    for (int i = 0; i < n; i++) {
        tx_buf[head % DEBUG_UART_BUFFER_SIZE] = (uint8_t)line[i];
        head++;
    }

    /* Publish the new head and arm TXE together. The IRQ only reads the
     * buffer, so it must not run between the head store and the enable, and
     * the head store must not move ahead of the byte writes. */
    __disable_irq();
    tx_head = head;
    if (tx_tail != tx_head) {
        __HAL_UART_ENABLE_IT(&huart_debug, UART_IT_TXE);
    }
    __enable_irq();
}

void debug_uart_irq_handler(void)
{
    USART_TypeDef *uart = huart_debug.Instance;

    if ((uart->ISR & USART_ISR_TXE_TXFNF) != 0u &&
        (uart->CR1 & USART_CR1_TXEIE_TXFNFIE) != 0u) {
        if (tx_tail != tx_head) {
            uart->TDR = tx_buf[tx_tail % DEBUG_UART_BUFFER_SIZE];
            tx_tail = tx_tail + 1u;
        } else {
            __HAL_UART_DISABLE_IT(&huart_debug, UART_IT_TXE);
        }
    }

    /* Receive is unused; clear error flags so they cannot latch. */
    uart->ICR = USART_ICR_ORECF | USART_ICR_FECF | USART_ICR_NECF | USART_ICR_PECF;
}
#endif /* DEBUG_UART_ENABLE */

void debug_printf(const char *fmt, ...)
{
    char line[128];
    va_list args;

    va_start(args, fmt);
    int n = vsnprintf(line, sizeof(line), fmt, args);
    va_end(args);
    if (n <= 0) {
        return;
    }
    if ((size_t)n >= sizeof(line)) {
        n = (int)sizeof(line) - 1;
    }

#if DEBUG_UART_ENABLE
    debug_uart_write(line, n);
#endif
    harness_uart_write(line, n);
}

#endif /* DEBUG_PRINT_ENABLE */
