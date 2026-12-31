/*
 * stm32g0xx_it.c - Cortex-M0+ exception and peripheral interrupt handlers.
 */
#include "main.h"
#include "stm32g0xx_it.h"

#include "debug_uart.h"
#include "harness_uart.h"

void NMI_Handler(void)
{
    while (1) {
    }
}

void HardFault_Handler(void)
{
    while (1) {
    }
}

void SVC_Handler(void)
{
}

void PendSV_Handler(void)
{
}

void SysTick_Handler(void)
{
    HAL_IncTick();
}

/* Debug UART (DEBUG_UART in board_pins.h). Rename if the USART changes. */
void USART2_LPUART2_IRQHandler(void)
{
    debug_uart_irq_handler();
}

#if HARNESS_UART_ENABLE
/* Harness console (HARNESS_UART in board_pins.h). Rename if the USART changes. */
void USART1_IRQHandler(void)
{
    harness_uart_irq_handler();
}
#endif
