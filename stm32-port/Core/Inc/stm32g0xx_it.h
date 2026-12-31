#ifndef STM32G0XX_IT_H
#define STM32G0XX_IT_H

void NMI_Handler(void);
void HardFault_Handler(void);
void SVC_Handler(void);
void PendSV_Handler(void);
void SysTick_Handler(void);
void USART2_LPUART2_IRQHandler(void);
void USART1_IRQHandler(void);

#endif /* STM32G0XX_IT_H */
