/*
 * harness_uart.h - optional read-only console on the main harness (USART1).
 *
 * Mirrors every line debug_printf produces. Lines go into a ring buffer that
 * the UART interrupt drains; a line that does not fit is dropped whole, so
 * the firmware never waits on this port, whatever the cable is doing.
 *
 * Transmit only: the receiver is never enabled and there is no receive API,
 * so nothing on the harness RX wire can reach the firmware.
 * With HARNESS_UART_ENABLE = 0 every call compiles to nothing.
 */
#ifndef HARNESS_UART_H
#define HARNESS_UART_H

#include "pdu_config.h"

#if HARNESS_UART_ENABLE
/* Main-loop context only (single producer). len is in bytes. */
void harness_uart_write(const char *line, int len);
void harness_uart_irq_handler(void);
#else
#define harness_uart_write(line, len) ((void)0)
#define harness_uart_irq_handler()    ((void)0)
#endif

#endif /* HARNESS_UART_H */
