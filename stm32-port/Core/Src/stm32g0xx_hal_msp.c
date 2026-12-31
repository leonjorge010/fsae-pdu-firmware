/*
 * stm32g0xx_hal_msp.c - peripheral clocks and pin muxing (CubeMX style).
 * Pins come from board_pins.h.
 */
#include "main.h"

void HAL_MspInit(void)
{
    __HAL_RCC_SYSCFG_CLK_ENABLE();
    __HAL_RCC_PWR_CLK_ENABLE();

    /* Release the UCPD dead-battery pull-downs on PA8, PB15, PD0 and PD2 so
     * those pins behave as normal GPIOs. */
    HAL_SYSCFG_StrobeDBattpinsConfig(SYSCFG_CFGR1_UCPD1_STROBE | SYSCFG_CFGR1_UCPD2_STROBE);
}

static void analog_pin(GPIO_TypeDef *port, uint16_t pin)
{
    GPIO_InitTypeDef init = {0};
    init.Pin = pin;
    init.Mode = GPIO_MODE_ANALOG;
    init.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(port, &init);
}

static void af_pin(GPIO_TypeDef *port, uint16_t pin, uint8_t af)
{
    GPIO_InitTypeDef init = {0};
    init.Pin = pin;
    init.Mode = GPIO_MODE_AF_PP;
    init.Pull = GPIO_NOPULL;
    init.Speed = GPIO_SPEED_FREQ_LOW;
    init.Alternate = af;
    HAL_GPIO_Init(port, &init);
}

void HAL_ADC_MspInit(ADC_HandleTypeDef *hadc)
{
    if (hadc->Instance == ADC1) {
        __HAL_RCC_ADC_CLK_ENABLE();
        analog_pin(LV_SENSE_PORT, LV_SENSE_PIN);
        analog_pin(U7_IS_PORT, U7_IS_PIN);
        analog_pin(U8_IS_PORT, U8_IS_PIN);
        analog_pin(U9_IS_PORT, U9_IS_PIN);
        analog_pin(I_TOTAL_PORT, I_TOTAL_PIN);
    }
}

void HAL_FDCAN_MspInit(FDCAN_HandleTypeDef *hfdcan)
{
    if (hfdcan->Instance == FDCAN1) {
        __HAL_RCC_FDCAN_CLK_ENABLE();
        af_pin(CAN_RX_PORT, CAN_RX_PIN, CAN_GPIO_AF);
        af_pin(CAN_TX_PORT, CAN_TX_PIN, CAN_GPIO_AF);
    }
}

void HAL_TIM_PWM_MspInit(TIM_HandleTypeDef *htim)
{
    if (htim->Instance == DRS_TIM) {
        DRS_TIM_CLK_ENABLE();
        af_pin(DRS_PWM_PORT, DRS_PWM_PIN, DRS_TIM_AF);
    }
#if BUZZER_PASSIVE_PWM
    if (htim->Instance == BUZZER_TIM) {
        /* Clock only. The pin stays a GPIO driven low until pdu_app
         * connects it to the timer for an actual buzz. */
        BUZZER_TIM_CLK_ENABLE();
    }
#endif
}

void HAL_UART_MspInit(UART_HandleTypeDef *huart)
{
    if (huart->Instance == DEBUG_UART) {
        DEBUG_UART_CLK_ENABLE();
        af_pin(DEBUG_UART_TX_PORT, DEBUG_UART_TX_PIN, DEBUG_UART_AF);
        af_pin(DEBUG_UART_RX_PORT, DEBUG_UART_RX_PIN, DEBUG_UART_AF);
        HAL_NVIC_SetPriority(DEBUG_UART_IRQn, 3, 0);
        HAL_NVIC_EnableIRQ(DEBUG_UART_IRQn);
    }
#if HARNESS_UART_ENABLE
    if (huart->Instance == HARNESS_UART) {
        HARNESS_UART_CLK_ENABLE();
        af_pin(HARNESS_UART_TX_PORT, HARNESS_UART_TX_PIN, HARNESS_UART_AF);
        /* Unused input: analog, so a floating harness wire cannot toggle it. */
        analog_pin(HARNESS_UART_RX_PORT, HARNESS_UART_RX_PIN);
        HAL_NVIC_SetPriority(HARNESS_UART_IRQn, 3, 0);
        HAL_NVIC_EnableIRQ(HARNESS_UART_IRQn);
    }
#endif
}
