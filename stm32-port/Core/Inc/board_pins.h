/*
 * board_pins.h - every MCU pin used by the PDU firmware, in one place.
 *
 * Target: STM32G0B1RET6 (LQFP64).
 *
 * !!! ALL PIN ASSIGNMENTS BELOW ARE PLACEHOLDERS (TODO) !!!
 * The PDU schematic is not finished. These pins were picked only so the
 * firmware compiles with valid alternate functions; they are NOT the
 * board's real wiring. Before flashing a real board, check every entry
 * against the final schematic, update it here AND in the CubeMX
 * configuration (see stm32-port/CUBEMX.md), then define
 * BOARD_PINS_CONFIRMED (for example with -DBOARD_PINS_CONFIRMED) to
 * silence the build warning in main.c.
 *
 * Pins to keep free: PA13/PA14 (SWDIO/SWCLK for the ST-Link, STDC14),
 * PF0/PF1 (8 MHz HSE crystal), PF2 (NRST).
 *
 * The BSPD fault input must be on a 5 V-tolerant (FT) pin: its BAT54S
 * clamp lets it sit near 3.5 V on a fault. Check the I/O structure
 * column of the datasheet pin table for the final pin.
 */
#ifndef BOARD_PINS_H
#define BOARD_PINS_H

/* ---------------------------------------------------------------------------
 * CAN: internal FDCAN1 (classic mode) -> TCAN1044 transceiver
 * ------------------------------------------------------------------------- */
#define CAN_RX_PORT             GPIOD        /* TODO: final pin (placeholder PD0) */
#define CAN_RX_PIN              GPIO_PIN_0
#define CAN_TX_PORT             GPIOD        /* TODO: final pin (placeholder PD1) */
#define CAN_TX_PIN              GPIO_PIN_1
#define CAN_GPIO_AF             GPIO_AF3_FDCAN1

/* TCAN1044 STB is hardwired to GND on this board, so the transceiver is
 * always in normal mode. There is no MCU STB pin. */

/* ---------------------------------------------------------------------------
 * Smart high-side switches (Infineon BTS, logic-level IN pins, active high)
 *
 *   U7 BTS7008-2EPA: IN0 = water pump,   IN1 = radiator fan
 *   U8 BTS7200-2EPA: IN0 = brake light,  IN1 = buzzer
 *   U9 BTS7008-2EPA: IN0 = battery fan,  IN1 = spare (held off)
 * ------------------------------------------------------------------------- */
#define PUMP_PORT               GPIOB        /* U7 IN0. TODO: final pin (placeholder PB0) */
#define PUMP_PIN                GPIO_PIN_0
#define RAD_FAN_PORT            GPIOB        /* U7 IN1. TODO: final pin (placeholder PB1) */
#define RAD_FAN_PIN             GPIO_PIN_1

#define BRAKE_LIGHT_PORT        GPIOB        /* U8 IN0. TODO: final pin (placeholder PB11) */
#define BRAKE_LIGHT_PIN         GPIO_PIN_11
#define BUZZER_PORT             GPIOA        /* U8 IN1. TODO: final pin (placeholder PA7) */
#define BUZZER_PIN              GPIO_PIN_7

#define BAT_FAN_PORT            GPIOB        /* U9 IN0. TODO: final pin (placeholder PB14) */
#define BAT_FAN_PIN             GPIO_PIN_14
#define SPARE_OUT_PORT          GPIOC        /* U9 IN1. TODO: final pin (placeholder PC6) */
#define SPARE_OUT_PIN           GPIO_PIN_6

/* Only used when BUZZER_PASSIVE_PWM = 1 (pdu_config.h): the buzzer pin must
 * then be a timer channel. Placeholder: PA7 = TIM14_CH1 (AF4). */
#define BUZZER_TIM              TIM14        /* TODO: must match the final buzzer pin */
#define BUZZER_TIM_CHANNEL      TIM_CHANNEL_1
#define BUZZER_TIM_AF           GPIO_AF4_TIM14
#define BUZZER_TIM_CLK_ENABLE() __HAL_RCC_TIM14_CLK_ENABLE()

/* BTS diagnosis pins. These are MCU-driven GPIO outputs. Pin numbers are
 * still TODO placeholders. DEN enables the IS current output (driven high
 * at boot so current sense is on). DSEL picks the channel (driven low at
 * boot, channel 0). */
#define U7_DEN_PORT             GPIOB        /* TODO: final pin (placeholder PB2) */
#define U7_DEN_PIN              GPIO_PIN_2
#define U7_DSEL_PORT            GPIOB        /* TODO: final pin (placeholder PB10) */
#define U7_DSEL_PIN             GPIO_PIN_10
#define U8_DEN_PORT             GPIOB        /* TODO: final pin (placeholder PB12) */
#define U8_DEN_PIN              GPIO_PIN_12
#define U8_DSEL_PORT            GPIOB        /* TODO: final pin (placeholder PB13) */
#define U8_DSEL_PIN             GPIO_PIN_13
#define U9_DEN_PORT             GPIOC        /* TODO: final pin (placeholder PC7) */
#define U9_DEN_PIN              GPIO_PIN_7
#define U9_DSEL_PORT            GPIOC        /* TODO: final pin (placeholder PC9) */
#define U9_DSEL_PIN             GPIO_PIN_9

/* ---------------------------------------------------------------------------
 * Analog inputs (ADC1, 12-bit, VREF+ = VDDA = 3.3 V)
 * ------------------------------------------------------------------------- */
#define LV_SENSE_PORT           GPIOA        /* 100k/20k divider. TODO: final pin (placeholder PA0) */
#define LV_SENSE_PIN            GPIO_PIN_0
#define LV_SENSE_ADC_CHANNEL    ADC_CHANNEL_0

#define U7_IS_PORT              GPIOA        /* TODO: final pin (placeholder PA1) */
#define U7_IS_PIN               GPIO_PIN_1
#define U7_IS_ADC_CHANNEL       ADC_CHANNEL_1
#define U8_IS_PORT              GPIOA        /* TODO: final pin (placeholder PA4) */
#define U8_IS_PIN               GPIO_PIN_4
#define U8_IS_ADC_CHANNEL       ADC_CHANNEL_4
#define U9_IS_PORT              GPIOA        /* TODO: final pin (placeholder PA5) */
#define U9_IS_PIN               GPIO_PIN_5
#define U9_IS_ADC_CHANNEL       ADC_CHANNEL_5

/* ---------------------------------------------------------------------------
 * BSPD fault input, active high. BSPD side: open-drain 2N7002 with a 10k
 * pull-up to the BSPD's 5 V (low = good, high = fault). PDU side: 10k
 * series resistor, BAT54S clamp to 3.3 V, and a 100k pull-up to 3.3 V
 * fitted on every board on the MCU side of both, so an unplugged cable
 * reads high = fault. Optional 10 nF pin to GND (recommended fitted). No
 * pull-down ever. The MCU internal pull is always NONE (no internal
 * pull-up or pull-down). Debounced in pdu_logic (BSPD_DEBOUNCE_MS, see pdu_config.h).
 * PIN SELECTION: must be a 5 V-tolerant (FT) pin; the clamp lets it sit
 * near 3.5 V on a fault. Placeholder PC0 is FT_a on the STM32G0B1
 * (LQFP64 pin 13, DS13560): 5 V tolerant, with an analog switch that is
 * off in GPIO input mode, so this placeholder meets the FT rule.
 * ------------------------------------------------------------------------- */
#define BSPD_FAULT_PORT         GPIOC        /* TODO: final pin (placeholder PC0, FT_a) */
#define BSPD_FAULT_PIN          GPIO_PIN_0

/* ---------------------------------------------------------------------------
 * DRS servo PWM (50 Hz timer PWM)
 * ------------------------------------------------------------------------- */
#define DRS_PWM_PORT            GPIOA        /* TODO: final pin (placeholder PA6) */
#define DRS_PWM_PIN             GPIO_PIN_6
#define DRS_TIM                 TIM3         /* TODO: must match the final DRS pin */
#define DRS_TIM_CHANNEL         TIM_CHANNEL_1
#define DRS_TIM_AF              GPIO_AF1_TIM3
#define DRS_TIM_CLK_ENABLE()    __HAL_RCC_TIM3_CLK_ENABLE()

/* ---------------------------------------------------------------------------
 * Debug UART -> ST-Link V3 virtual COM port (STDC14 pins 13/14).
 * If the USART changes, also rename the IRQ handler in stm32g0xx_it.c.
 * ------------------------------------------------------------------------- */
#define DEBUG_UART              USART2       /* TODO: confirm USART routed to STDC14 VCP */
#define DEBUG_UART_IRQn         USART2_LPUART2_IRQn
#define DEBUG_UART_CLK_ENABLE() __HAL_RCC_USART2_CLK_ENABLE()
#define DEBUG_UART_TX_PORT      GPIOA        /* TODO: final pin (placeholder PA2) */
#define DEBUG_UART_TX_PIN       GPIO_PIN_2
#define DEBUG_UART_RX_PORT      GPIOA        /* TODO: final pin (placeholder PA3) */
#define DEBUG_UART_RX_PIN       GPIO_PIN_3
#define DEBUG_UART_AF           GPIO_AF1_USART2

#endif /* BOARD_PINS_H */
