/*
 * main.h - CubeMX-style main header for the PDU firmware.
 */
#ifndef MAIN_H
#define MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

#include "stm32g0xx_hal.h"

/* USER CODE BEGIN Includes */
#include "board_pins.h"
#include "pdu_config.h"
/* USER CODE END Includes */

extern ADC_HandleTypeDef   hadc1;
extern FDCAN_HandleTypeDef hfdcan1;
extern TIM_HandleTypeDef   htim_drs;
extern TIM_HandleTypeDef   htim_buzzer;
extern UART_HandleTypeDef  huart_debug;
extern UART_HandleTypeDef  huart_harness;

void Error_Handler(void);

#ifdef __cplusplus
}
#endif

#endif /* MAIN_H */
