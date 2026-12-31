/*
 * debug_uart.h - optional, non-blocking debug output on the ST-Link VCP.
 *
 * Text goes into a ring buffer that the UART interrupt drains. If the
 * buffer is full the text is dropped; the firmware never waits on serial.
 * debug_printf formats each line once and hands it to every enabled port:
 * this one (DEBUG_UART_ENABLE) and the harness console (HARNESS_UART_ENABLE,
 * harness_uart.h). With both at 0 every call compiles to nothing.
 */
#ifndef DEBUG_UART_H
#define DEBUG_UART_H

#include "pdu_config.h"

#if DEBUG_PRINT_ENABLE
void debug_printf(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
#else
#define debug_printf(...)        ((void)0)
#endif

#if DEBUG_UART_ENABLE
void debug_uart_irq_handler(void);
#else
#define debug_uart_irq_handler() ((void)0)
#endif

#endif /* DEBUG_UART_H */
