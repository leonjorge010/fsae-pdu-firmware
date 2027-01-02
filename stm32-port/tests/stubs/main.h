/*
 * Host stand-in for Core/Inc/main.h: just enough of the USART, USB and RCC
 * registers and HAL macros to run debug_uart.c, harness_uart.c and usb_gate.c
 * on a PC. Bit positions match the STM32G0B1.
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

typedef struct {
    volatile uint32_t BCDR;
} USB_DRD_TypeDef;

typedef struct {
    volatile uint32_t APBRSTR1, APBENR1;
} RCC_TypeDef;

extern USB_DRD_TypeDef fake_usb;
extern RCC_TypeDef fake_rcc;
#define USB_DRD_FS              (&fake_usb)
#define RCC                     (&fake_rcc)

#define USB_BCDR_DPPU           (1u << 15)
#define RCC_APBRSTR1_USBRST     (1u << 13)
#define RCC_APBENR1_USBEN       (1u << 13)

#define SET_BIT(reg, bit)       ((reg) |= (bit))
#define CLEAR_BIT(reg, bit)     ((reg) &= ~(bit))

#define __HAL_RCC_USB_FORCE_RESET()     SET_BIT(RCC->APBRSTR1, RCC_APBRSTR1_USBRST)
#define __HAL_RCC_USB_CLK_DISABLE()     CLEAR_BIT(RCC->APBENR1, RCC_APBENR1_USBEN)
#define __HAL_RCC_USB_IS_CLK_DISABLED() ((RCC->APBENR1 & RCC_APBENR1_USBEN) == 0u)

#endif /* MAIN_H */
