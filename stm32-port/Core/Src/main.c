/*
 * main.c - STM32G0B1RET6 PDU firmware entry point.
 *
 * Laid out like a CubeMX-generated main.c: clock and peripheral init in
 * MX_*() functions, application code in pdu_app.c. If the project is
 * regenerated from CubeMX, keep the code between USER CODE markers and the
 * peripheral settings listed in CUBEMX.md.
 *
 * Ported from the original Arduino PDU code by Jacob Santos and
 * Christian Kuklis, CBU Lancers Electric Racing.
 */
#include "main.h"

/* USER CODE BEGIN Includes */
#include "pdu_app.h"

#ifndef BOARD_PINS_CONFIRMED
#warning "BOARD_PINS_CONFIRMED is not defined: board_pins.h matches the schematic dated 2027-01-01 (Rev 0.1 label); the Makefile defines it, add it to other build systems"
#endif
/* USER CODE END Includes */

ADC_HandleTypeDef   hadc1;
FDCAN_HandleTypeDef hfdcan1;
TIM_HandleTypeDef   htim_drs;
TIM_HandleTypeDef   htim_buzzer;
UART_HandleTypeDef  huart_debug;
UART_HandleTypeDef  huart_harness;
IWDG_HandleTypeDef  hiwdg;

_Static_assert(IWDG_RELOAD_VALUE > 0u && IWDG_RELOAD_VALUE <= 4095u, "IWDG reload");
_Static_assert(IWDG_PRESCALER_DIV == 32u, "IWDG prescaler constant must match IWDG_PRESCALER_32");

static void SystemClock_Config(void);
static void MX_IWDG_Init(void);
static void MX_GPIO_Init(void);
static void MX_ADC1_Init(void);
static void MX_FDCAN1_Init(void);
static void MX_TIM_DRS_Init(void);
#if BUZZER_PASSIVE_PWM
static void MX_TIM_BUZZER_Init(void);
#endif
#if DEBUG_UART_ENABLE
static void MX_DEBUG_UART_Init(void);
#endif
#if HARNESS_UART_ENABLE
static void MX_HARNESS_UART_Init(void);
#endif

int main(void)
{
    HAL_Init();
    /* LSI is independent of the HSE, so a failed clock start still resets. */
    MX_IWDG_Init();
    SystemClock_Config();

    MX_GPIO_Init();
    MX_ADC1_Init();
    MX_FDCAN1_Init();
    MX_TIM_DRS_Init();
#if BUZZER_PASSIVE_PWM
    MX_TIM_BUZZER_Init();
#endif
#if DEBUG_UART_ENABLE
    MX_DEBUG_UART_Init();
#endif
#if HARNESS_UART_ENABLE
    MX_HARNESS_UART_Init();
#endif

    /* USER CODE BEGIN 2 */
    pdu_app_init();
    /* USER CODE END 2 */

    while (1) {
        /* USER CODE BEGIN 3 */
        (void)HAL_IWDG_Refresh(&hiwdg);
        pdu_app_run();
        /* USER CODE END 3 */
    }
}

/* ~1 s nominal. Frozen while the debugger is halted so a breakpoint
 * does not reset the chip. Once started, the IWDG cannot be stopped. */
static void MX_IWDG_Init(void)
{
    __HAL_DBGMCU_FREEZE_IWDG();

    hiwdg.Instance = IWDG;
    hiwdg.Init.Prescaler = IWDG_PRESCALER_32;
    hiwdg.Init.Reload = IWDG_RELOAD_VALUE;
    hiwdg.Init.Window = IWDG_WINDOW_DISABLE;
    if (HAL_IWDG_Init(&hiwdg) != HAL_OK) {
        Error_Handler();
    }
}

/*
 * 8 MHz HSE crystal -> PLL (M=1, N=16, R=2) -> SYSCLK 64 MHz.
 * AHB = APB = 64 MHz. FDCAN kernel clock = PCLK1 = 64 MHz.
 */
static void SystemClock_Config(void)
{
    RCC_OscInitTypeDef osc = {0};
    RCC_ClkInitTypeDef clk = {0};
    RCC_PeriphCLKInitTypeDef periph = {0};

    HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1);

    osc.OscillatorType = RCC_OSCILLATORTYPE_HSE;
    osc.HSEState = RCC_HSE_ON;
    osc.PLL.PLLState = RCC_PLL_ON;
    osc.PLL.PLLSource = RCC_PLLSOURCE_HSE;
    osc.PLL.PLLM = RCC_PLLM_DIV1;
    osc.PLL.PLLN = 16;
    osc.PLL.PLLP = RCC_PLLP_DIV2;
    osc.PLL.PLLQ = RCC_PLLQ_DIV2;
    osc.PLL.PLLR = RCC_PLLR_DIV2;
    if (HAL_RCC_OscConfig(&osc) != HAL_OK) {
        Error_Handler();
    }

    clk.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_PCLK1;
    clk.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
    clk.AHBCLKDivider = RCC_SYSCLK_DIV1;
    clk.APB1CLKDivider = RCC_HCLK_DIV1;
    if (HAL_RCC_ClockConfig(&clk, FLASH_LATENCY_2) != HAL_OK) {
        Error_Handler();
    }

    periph.PeriphClockSelection = RCC_PERIPHCLK_FDCAN | RCC_PERIPHCLK_ADC;
    periph.FdcanClockSelection = RCC_FDCANCLKSOURCE_PCLK1;
    periph.AdcClockSelection = RCC_ADCCLKSOURCE_SYSCLK;
    if (HAL_RCCEx_PeriphCLKConfig(&periph) != HAL_OK) {
        Error_Handler();
    }
}

static void gpio_output(GPIO_TypeDef *port, uint16_t pin, GPIO_PinState level)
{
    GPIO_InitTypeDef init = {0};
    HAL_GPIO_WritePin(port, pin, level);
    init.Pin = pin;
    init.Mode = GPIO_MODE_OUTPUT_PP;
    init.Pull = GPIO_NOPULL;
    init.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(port, &init);
}

static void MX_GPIO_Init(void)
{
    GPIO_InitTypeDef init = {0};

    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();
    __HAL_RCC_GPIOD_CLK_ENABLE();
    __HAL_RCC_GPIOF_CLK_ENABLE();

    /* All BTS IN pins start low (loads off). TCAN1044 STB is hardwired
     * to GND, so there is no STB GPIO. */
    gpio_output(PUMP_PORT, PUMP_PIN, GPIO_PIN_RESET);
    gpio_output(RAD_FAN_PORT, RAD_FAN_PIN, GPIO_PIN_RESET);
    gpio_output(BRAKE_LIGHT_PORT, BRAKE_LIGHT_PIN, GPIO_PIN_RESET);
    gpio_output(BAT_FAN_PORT, BAT_FAN_PIN, GPIO_PIN_RESET);
    gpio_output(SPARE_OUT_PORT, SPARE_OUT_PIN, GPIO_PIN_RESET);
    /* Low even when the passive-PWM timer owns the pin later. pdu_app
     * holds it low until the buzzer is actually commanded on. */
    gpio_output(BUZZER_PORT, BUZZER_PIN, GPIO_PIN_RESET);

    /* DEN on (current sense enabled), DSEL selects channel 0. */
    gpio_output(U7_DEN_PORT, U7_DEN_PIN, GPIO_PIN_SET);
    gpio_output(U7_DSEL_PORT, U7_DSEL_PIN, GPIO_PIN_RESET);
    gpio_output(U8_DEN_PORT, U8_DEN_PIN, GPIO_PIN_SET);
    gpio_output(U8_DSEL_PORT, U8_DSEL_PIN, GPIO_PIN_RESET);
    gpio_output(U9_DEN_PORT, U9_DEN_PIN, GPIO_PIN_SET);
    gpio_output(U9_DSEL_PORT, U9_DSEL_PIN, GPIO_PIN_RESET);

    init.Pin = BSPD_FAULT_PIN;
    init.Mode = GPIO_MODE_INPUT;
    init.Pull = BSPD_INPUT_PULL;
    HAL_GPIO_Init(BSPD_FAULT_PORT, &init);

    gpio_output(STATUS_LED_PORT, STATUS_LED_PIN, GPIO_PIN_RESET);

    /* PGOOD and BRAKE_PRESSED (open-drain comparator with an external 10k
     * pull-up to 3.3 V): plain inputs, internal pull NONE. */
    init.Pin = PGOOD_PIN;
    init.Mode = GPIO_MODE_INPUT;
    init.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(PGOOD_PORT, &init);

    init.Pin = BRAKE_PRESSED_PIN;
    init.Mode = GPIO_MODE_INPUT;
    init.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(BRAKE_PRESSED_PORT, &init);

    /* VBUS_DETECT: driven by the R66/R67 divider, internal pull NONE. */
    init.Pin = VBUS_DETECT_PIN;
    init.Mode = GPIO_MODE_INPUT;
    init.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(VBUS_DETECT_PORT, &init);
}

/*
 * ADC1: 12-bit, software-triggered 5-channel sequence (LV, U7 IS, U8 IS,
 * U9 IS, I_TOTAL), longest sample time (160.5 cycles) for the
 * high-impedance divider and the I_TOTAL RC filter (1k + 10 nF).
 * Auto-wait mode holds each next conversion until the previous result has
 * been read, so the main loop can collect results without blocking and
 * without overruns.
 *
 * I_TOTAL is ADC1_IN18. The "fully configurable" sequencer only holds
 * channels 0-14 (4-bit rank fields), so the fixed sequencer is used: it
 * converts every enabled channel in ascending channel number, which is
 * the rank order below. The assert keeps it that way.
 */
#define ADC_CH_NUM(ch) __LL_ADC_CHANNEL_TO_DECIMAL_NB(ch)
_Static_assert(ADC_CH_NUM(LV_SENSE_ADC_CHANNEL) < ADC_CH_NUM(U7_IS_ADC_CHANNEL) &&
               ADC_CH_NUM(U7_IS_ADC_CHANNEL) < ADC_CH_NUM(U8_IS_ADC_CHANNEL) &&
               ADC_CH_NUM(U8_IS_ADC_CHANNEL) < ADC_CH_NUM(U9_IS_ADC_CHANNEL) &&
               ADC_CH_NUM(U9_IS_ADC_CHANNEL) < ADC_CH_NUM(I_TOTAL_ADC_CHANNEL),
               "fixed ADC sequencer: channel numbers must ascend in pdu_sense.c read order");

static void MX_ADC1_Init(void)
{
    ADC_ChannelConfTypeDef ch = {0};
    static const uint32_t channels[] = {
        LV_SENSE_ADC_CHANNEL, U7_IS_ADC_CHANNEL, U8_IS_ADC_CHANNEL, U9_IS_ADC_CHANNEL,
        I_TOTAL_ADC_CHANNEL,
    };
    _Static_assert(sizeof(channels) / sizeof(channels[0]) == ADC_SEQ_LEN,
                   "ADC channel list must match ADC_SEQ_LEN");

    hadc1.Instance = ADC1;
    hadc1.Init.ClockPrescaler = ADC_CLOCK_ASYNC_DIV4;   /* 64 MHz / 4 = 16 MHz */
    hadc1.Init.Resolution = ADC_RESOLUTION_12B;
    hadc1.Init.DataAlign = ADC_DATAALIGN_RIGHT;
    hadc1.Init.ScanConvMode = ADC_SCAN_SEQ_FIXED;
    hadc1.Init.EOCSelection = ADC_EOC_SINGLE_CONV;
    hadc1.Init.LowPowerAutoWait = ENABLE;
    hadc1.Init.LowPowerAutoPowerOff = DISABLE;
    hadc1.Init.ContinuousConvMode = DISABLE;
    /* Ignored by the fixed sequencer (the length is the number of enabled
     * channels); set for clarity. */
    hadc1.Init.NbrOfConversion = ADC_SEQ_LEN;
    hadc1.Init.DiscontinuousConvMode = DISABLE;
    hadc1.Init.ExternalTrigConv = ADC_SOFTWARE_START;
    hadc1.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_NONE;
    hadc1.Init.DMAContinuousRequests = DISABLE;
    hadc1.Init.Overrun = ADC_OVR_DATA_PRESERVED;
    hadc1.Init.SamplingTimeCommon1 = ADC_SAMPLETIME_160CYCLES_5;
    hadc1.Init.SamplingTimeCommon2 = ADC_SAMPLETIME_160CYCLES_5;
    hadc1.Init.OversamplingMode = DISABLE;
    hadc1.Init.TriggerFrequencyMode = ADC_TRIGGER_FREQ_HIGH;
    if (HAL_ADC_Init(&hadc1) != HAL_OK) {
        Error_Handler();
    }

    for (uint32_t i = 0; i < ADC_SEQ_LEN; i++) {
        ch.Channel = channels[i];
        ch.Rank = ADC_RANK_CHANNEL_NUMBER;
        ch.SamplingTime = ADC_SAMPLINGTIME_COMMON_1;
        if (HAL_ADC_ConfigChannel(&hadc1, &ch) != HAL_OK) {
            Error_Handler();
        }
    }

    if (HAL_ADCEx_Calibration_Start(&hadc1) != HAL_OK) {
        Error_Handler();
    }
}

/*
 * FDCAN1 in classic CAN mode, 500 kbps (timing in pdu_config.h).
 * One standard-ID filter passes only 0x541 into RX FIFO 0; everything else
 * is rejected in hardware. Filters and start are done in pdu_can.c.
 */
static void MX_FDCAN1_Init(void)
{
    hfdcan1.Instance = FDCAN1;
    hfdcan1.Init.ClockDivider = FDCAN_CLOCK_DIV1;
    hfdcan1.Init.FrameFormat = FDCAN_FRAME_CLASSIC;
    hfdcan1.Init.Mode = FDCAN_MODE_NORMAL;
    hfdcan1.Init.AutoRetransmission = ENABLE;
    hfdcan1.Init.TransmitPause = DISABLE;
    hfdcan1.Init.ProtocolException = DISABLE;
    hfdcan1.Init.NominalPrescaler = CAN_NOMINAL_PRESCALER;
    hfdcan1.Init.NominalSyncJumpWidth = CAN_NOMINAL_SJW;
    hfdcan1.Init.NominalTimeSeg1 = CAN_NOMINAL_TSEG1;
    hfdcan1.Init.NominalTimeSeg2 = CAN_NOMINAL_TSEG2;
    /* Data-phase timing is unused in classic mode but must be valid. */
    hfdcan1.Init.DataPrescaler = 1;
    hfdcan1.Init.DataSyncJumpWidth = 1;
    hfdcan1.Init.DataTimeSeg1 = 1;
    hfdcan1.Init.DataTimeSeg2 = 1;
    hfdcan1.Init.StdFiltersNbr = 1;
    hfdcan1.Init.ExtFiltersNbr = 0;
    hfdcan1.Init.TxFifoQueueMode = FDCAN_TX_FIFO_OPERATION;
    if (HAL_FDCAN_Init(&hfdcan1) != HAL_OK) {
        Error_Handler();
    }
}

/* DRS servo: timer at 1 MHz (1 tick = 1 us), period 20000 us = 50 Hz. */
static void MX_TIM_DRS_Init(void)
{
    TIM_OC_InitTypeDef oc = {0};
    const uint32_t tick_hz = 1000000u;

    htim_drs.Instance = DRS_TIM;
    htim_drs.Init.Prescaler = (HAL_RCC_GetPCLK1Freq() / tick_hz) - 1u;
    htim_drs.Init.CounterMode = TIM_COUNTERMODE_UP;
    htim_drs.Init.Period = DRS_PWM_PERIOD_US - 1u;
    htim_drs.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
    htim_drs.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
    if (HAL_TIM_PWM_Init(&htim_drs) != HAL_OK) {
        Error_Handler();
    }

    oc.OCMode = TIM_OCMODE_PWM1;
    oc.Pulse = DRS_PULSE_CLOSED_US;
    oc.OCPolarity = TIM_OCPOLARITY_HIGH;
    oc.OCFastMode = TIM_OCFAST_DISABLE;
    if (HAL_TIM_PWM_ConfigChannel(&htim_drs, &oc, DRS_TIM_CHANNEL) != HAL_OK) {
        Error_Handler();
    }
}

#if BUZZER_PASSIVE_PWM
/* Passive buzzer: timer at 1 MHz, period = 1 / BUZZER_PWM_FREQ_HZ. */
static void MX_TIM_BUZZER_Init(void)
{
    TIM_OC_InitTypeDef oc = {0};
    const uint32_t tick_hz = 1000000u;

    htim_buzzer.Instance = BUZZER_TIM;
    htim_buzzer.Init.Prescaler = (HAL_RCC_GetPCLK1Freq() / tick_hz) - 1u;
    htim_buzzer.Init.CounterMode = TIM_COUNTERMODE_UP;
    htim_buzzer.Init.Period = (tick_hz / BUZZER_PWM_FREQ_HZ) - 1u;
    htim_buzzer.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
    htim_buzzer.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
    if (HAL_TIM_PWM_Init(&htim_buzzer) != HAL_OK) {
        Error_Handler();
    }

    oc.OCMode = TIM_OCMODE_PWM1;
    oc.Pulse = 0;   /* silent until the buzzer is commanded on */
    oc.OCPolarity = TIM_OCPOLARITY_HIGH;
    oc.OCFastMode = TIM_OCFAST_DISABLE;
    if (HAL_TIM_PWM_ConfigChannel(&htim_buzzer, &oc, BUZZER_TIM_CHANNEL) != HAL_OK) {
        Error_Handler();
    }
}
#endif

#if DEBUG_UART_ENABLE
static void MX_DEBUG_UART_Init(void)
{
    huart_debug.Instance = DEBUG_UART;
    huart_debug.Init.BaudRate = DEBUG_UART_BAUD;
    huart_debug.Init.WordLength = UART_WORDLENGTH_8B;
    huart_debug.Init.StopBits = UART_STOPBITS_1;
    huart_debug.Init.Parity = UART_PARITY_NONE;
    huart_debug.Init.Mode = UART_MODE_TX_RX;
    huart_debug.Init.HwFlowCtl = UART_HWCONTROL_NONE;
    huart_debug.Init.OverSampling = UART_OVERSAMPLING_16;
    huart_debug.Init.OneBitSampling = UART_ONE_BIT_SAMPLE_DISABLE;
    huart_debug.Init.ClockPrescaler = UART_PRESCALER_DIV1;
    huart_debug.AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;
    if (HAL_UART_Init(&huart_debug) != HAL_OK) {
        Error_Handler();
    }
}
#endif

#if HARNESS_UART_ENABLE
/* Transmit only: the receiver (RE) is never enabled, so harness RX traffic
 * cannot raise a flag or an interrupt. */
static void MX_HARNESS_UART_Init(void)
{
    huart_harness.Instance = HARNESS_UART;
    huart_harness.Init.BaudRate = HARNESS_UART_BAUD;
    huart_harness.Init.WordLength = UART_WORDLENGTH_8B;
    huart_harness.Init.StopBits = UART_STOPBITS_1;
    huart_harness.Init.Parity = UART_PARITY_NONE;
    huart_harness.Init.Mode = UART_MODE_TX;
    huart_harness.Init.HwFlowCtl = UART_HWCONTROL_NONE;
    huart_harness.Init.OverSampling = UART_OVERSAMPLING_16;
    huart_harness.Init.OneBitSampling = UART_ONE_BIT_SAMPLE_DISABLE;
    huart_harness.Init.ClockPrescaler = UART_PRESCALER_DIV1;
    huart_harness.AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;
    if (HAL_UART_Init(&huart_harness) != HAL_OK) {
        /* A console must not stop the PDU, so no Error_Handler here. With its
         * IRQ off the buffer fills once and every later line is dropped. */
        HAL_NVIC_DisableIRQ(HARNESS_UART_IRQn);
    }
}
#endif

/* Unrecoverable init error (for example a dead HSE crystal): halt. */
void Error_Handler(void)
{
    __disable_irq();
    while (1) {
    }
}

#ifdef USE_FULL_ASSERT
void assert_failed(uint8_t *file, uint32_t line)
{
    (void)file;
    (void)line;
}
#endif
