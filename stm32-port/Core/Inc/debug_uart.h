/*
 * debug_uart.h - optional, non-blocking debug output on the ST-Link VCP.
 *
 * Text goes into a ring buffer that the UART interrupt drains. If the
 * buffer is full the text is dropped; the firmware never waits on serial.
 * With DEBUG_UART_ENABLE = 0 every call compiles to nothing.
 */
#ifndef DEBUG_UART_H
#define DEBUG_UART_H

#include "pdu_config.h"

#if DEBUG_UART_ENABLE
void debug_printf(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
void debug_uart_irq_handler(void);
#else
#define debug_printf(...)        ((void)0)
#define debug_uart_irq_handler() ((void)0)
#endif

#endif /* DEBUG_UART_H */
