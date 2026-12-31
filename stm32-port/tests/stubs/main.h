/*
 * Host stand-in for Core/Inc/main.h: just enough of the USART registers and
 * HAL macros to run debug_uart.c and harness_uart.c on a PC. Bit positions
 * match the STM32G0B1.
 */
#ifndef MAIN_H
#define MAIN_H

#include <stddef.h>
#include <stdint.h>

#include "pdu_config.h"

typedef struct {
    volatile uint32_t CR1, ISR, ICR, RDR, TDR;
} USART_TypeDef;

typedef struct {
    USART_TypeDef *Instance;
} UART_HandleTypeDef;

#define USART_CR1_TXEIE_TXFNFIE (1u << 7)
#define USART_ISR_PE            (1u << 0)
#define USART_ISR_FE            (1u << 1)
#define USART_ISR_NE            (1u << 2)
#define USART_ISR_ORE           (1u << 3)
#define USART_ISR_RXNE_RXFNE    (1u << 5)
#define USART_ISR_TXE_TXFNF     (1u << 7)
#define USART_ICR_PECF          (1u << 0)
#define USART_ICR_FECF          (1u << 1)
#define USART_ICR_NECF          (1u << 2)
#define USART_ICR_ORECF         (1u << 3)

#define UART_IT_TXE                    USART_CR1_TXEIE_TXFNFIE
#define __HAL_UART_ENABLE_IT(h, it)    ((h)->Instance->CR1 |= (it))
#define __HAL_UART_DISABLE_IT(h, it)   ((h)->Instance->CR1 &= ~(it))

extern int irq_off_depth;
#define __disable_irq() ((void)irq_off_depth++)
#define __enable_irq()  ((void)irq_off_depth--)

extern UART_HandleTypeDef huart_debug;
extern UART_HandleTypeDef huart_harness;

#endif /* MAIN_H */
