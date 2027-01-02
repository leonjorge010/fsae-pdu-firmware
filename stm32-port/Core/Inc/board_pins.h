/*
 * board_pins.h - every MCU pin used by the PDU firmware, in one place.
 *
 * Target: STM32G0B1RET6 (LQFP64).
 *
 * Pin assignments follow the PDU pin map from schematic Rev 0.1 dated
 * 2026-12-28. PC10 (net VBUS_SENSE) was added per the schematic dated
 * 2027-01-01; it is the only MCU pin change since 2026-12-28. The latest
 * schematic used for that net name is 2027-01-01c. "net" in a comment is
 * the schematic net name; the C names differ. If a pin changes in a later
 * revision, update it here AND in the CubeMX configuration (see
 * stm32-port/CUBEMX.md). The Makefile defines BOARD_PINS_CONFIRMED by
 * default; a build without it (for example `make BOARD_DEFS=`) prints a
 * warning in main.c. This firmware has not been run on hardware.
 *
 * Pins to keep free: PA13/PA14 (SWDIO/SWCLK for the ST-Link, STDC14),
 * PF0/PF1 (8 MHz HSE crystal), PF2 (NRST).
 *
 * The BSPD fault input must be on a 5 V-tolerant (FT) pin: its BAT54S
 * clamp lets it sit near 3.5 V on a fault. Check the I/O structure
 * column of the datasheet pin table if the pin ever moves.
 */
#ifndef BOARD_PINS_H
#define BOARD_PINS_H

/* ---------------------------------------------------------------------------
 * CAN: internal FDCAN1 (classic mode) -> TCAN1044 transceiver
 * ------------------------------------------------------------------------- */
#define CAN_RX_PORT             GPIOD        /* PD0 */
#define CAN_RX_PIN              GPIO_PIN_0
#define CAN_TX_PORT             GPIOD        /* PD1 */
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
#define PUMP_PORT               GPIOB        /* U7 IN0, PB0, net PUMP_EN */
#define PUMP_PIN                GPIO_PIN_0
#define RAD_FAN_PORT            GPIOB        /* U7 IN1, PB1, net RADIATOR_FAN_EN */
#define RAD_FAN_PIN             GPIO_PIN_1

#define BRAKE_LIGHT_PORT        GPIOB        /* U8 IN0, PB11, net BRAKE_LIGHT_CMD */
#define BRAKE_LIGHT_PIN         GPIO_PIN_11
#define BUZZER_PORT             GPIOA        /* U8 IN1, PA7, net BUZZER_EN */
#define BUZZER_PIN              GPIO_PIN_7

#define BAT_FAN_PORT            GPIOB        /* U9 IN0, PB14, net BATTERY_FAN_EN */
#define BAT_FAN_PIN             GPIO_PIN_14
#define SPARE_OUT_PORT          GPIOC        /* U9 IN1, PC6, net SPARE_LOAD_EN */
#define SPARE_OUT_PIN           GPIO_PIN_6

/* Only used when BUZZER_PASSIVE_PWM = 1 (pdu_config.h): the buzzer pin must
 * then be a timer channel. PA7 = TIM14_CH1 (AF4). */
#define BUZZER_TIM              TIM14
#define BUZZER_TIM_CHANNEL      TIM_CHANNEL_1
#define BUZZER_TIM_AF           GPIO_AF4_TIM14
#define BUZZER_TIM_CLK_ENABLE() __HAL_RCC_TIM14_CLK_ENABLE()

/* BTS diagnosis pins, MCU-driven GPIO outputs. DEN enables the IS current
 * output (driven high at boot so current sense is on). DSEL picks the
 * channel (driven low at boot, channel 0). */
#define U7_DEN_PORT             GPIOB        /* PB2, net COOLING_DIAG_EN */
#define U7_DEN_PIN              GPIO_PIN_2
#define U7_DSEL_PORT            GPIOB        /* PB10, net COOLING_DIAG_SEL */
#define U7_DSEL_PIN             GPIO_PIN_10
#define U8_DEN_PORT             GPIOB        /* PB12, net AUX_DIAG_EN */
#define U8_DEN_PIN              GPIO_PIN_12
#define U8_DSEL_PORT            GPIOB        /* PB13, net AUX_DIAG_SEL */
#define U8_DSEL_PIN             GPIO_PIN_13
#define U9_DEN_PORT             GPIOC        /* PC7, net BATT_FAN_DIAG_EN */
#define U9_DEN_PIN              GPIO_PIN_7
#define U9_DSEL_PORT            GPIOC        /* PC9, net BATT_FAN_DIAG_SEL */
#define U9_DSEL_PIN             GPIO_PIN_9

/* ---------------------------------------------------------------------------
 * Analog inputs (ADC1, 12-bit, VREF+ = VDDA = 3.3 V)
 *
 * IN18 does not fit the 4-bit rank fields of the "fully configurable"
 * sequencer (channels 0-14 only), so ADC1 runs the fixed sequencer, which
 * converts the enabled channels in ascending channel number. Keep the
 * channel numbers in the order pdu_sense.c reads them:
 * LV (0) < U7 IS (1) < U8 IS (4) < U9 IS (5) < I_TOTAL (18).
 * ------------------------------------------------------------------------- */
#define LV_SENSE_PORT           GPIOA        /* LV_SENSE, PA0, 100k/20k divider (/6) */
#define LV_SENSE_PIN            GPIO_PIN_0
#define LV_SENSE_ADC_CHANNEL    ADC_CHANNEL_0

#define U7_IS_PORT              GPIOA        /* PA1, net COOLING_ISENSE */
#define U7_IS_PIN               GPIO_PIN_1
#define U7_IS_ADC_CHANNEL       ADC_CHANNEL_1
#define U8_IS_PORT              GPIOA        /* PA4, net AUX_ISENSE */
#define U8_IS_PIN               GPIO_PIN_4
#define U8_IS_ADC_CHANNEL       ADC_CHANNEL_4
#define U9_IS_PORT              GPIOA        /* PA5, net BATT_FAN_ISENSE */
#define U9_IS_PIN               GPIO_PIN_5
#define U9_IS_ADC_CHANNEL       ADC_CHANNEL_5

/* Total LV current: INA186A4 (gain 200) across a 0.5 mOhm shunt = 100 mV/A,
 * through a 1k + 10 nF RC filter. Scaling is in pdu_config.h.
 * CURRENT_SENSE_SIGNAL (J1-7, J5-5) is not a PDU signal: J1-7 is a harness
 * pass-through from the tractive current sensor to the BSPD. R65 1k taps
 * I_TOTAL after the R52 1k / C46 10 nF filter; R65 is under review and may
 * be removed. Firmware assumes PC5 / I_TOTAL is unloaded. */
#define I_TOTAL_PORT            GPIOC        /* I_TOTAL, PC5 (LQFP64 pin 26) */
#define I_TOTAL_PIN             GPIO_PIN_5
#define I_TOTAL_ADC_CHANNEL     ADC_CHANNEL_18

/* ---------------------------------------------------------------------------
 * BSPD fault input, active high. BSPD side: open-drain 2N7002 with a 10k
 * pull-up to the BSPD's 5 V (low = good, high = fault). PDU side: 10k
 * series resistor, BAT54S clamp to 3.3 V, and a 100k pull-up to 3.3 V
 * fitted on every board on the MCU side of both, so an unplugged cable
 * reads high = fault. Optional 10 nF pin to GND (recommended fitted). No
 * pull-down ever. The MCU internal pull is always NONE (no internal
 * pull-up or pull-down). Debounced in pdu_logic (BSPD_DEBOUNCE_MS, see pdu_config.h).
 * PIN SELECTION: must be a 5 V-tolerant (FT) pin; the clamp lets it sit
 * near 3.5 V on a fault. PC0 is FT_a on the STM32G0B1 (LQFP64 pin 13,
 * DS13560): 5 V tolerant, with an analog switch that is off in GPIO input
 * mode, so it meets the FT rule.
 * ------------------------------------------------------------------------- */
#define BSPD_FAULT_PORT         GPIOC        /* BSPD_FAULT_IN, PC0 (FT_a) */
#define BSPD_FAULT_PIN          GPIO_PIN_0

/* ---------------------------------------------------------------------------
 * Board status and monitor pins. PGOOD and BRAKE_PRESSED are read for the
 * debug output only; they are not sent on CAN.
 * ------------------------------------------------------------------------- */
#define STATUS_LED_PORT         GPIOB        /* PB3, push-pull output, heartbeat */
#define STATUS_LED_PIN          GPIO_PIN_3

/* PGOOD and BRAKE_PRESSED: open-drain outputs with an external 10k
 * pull-up to 3.3 V, so the internal pull is NONE. */
#define PGOOD_PORT              GPIOC        /* PC1, input */
#define PGOOD_PIN               GPIO_PIN_1

/* PC8 BRAKE_PRESSED must stay a GPIO input and never be driven as an
 * output. A 47k series resistor may be added on this net. */
#define BRAKE_PRESSED_PORT      GPIOC        /* PC8, input only */
#define BRAKE_PRESSED_PIN       GPIO_PIN_8

/* ---------------------------------------------------------------------------
 * USB VBUS sense, digital input, high = VBUS present. Schematic net
 * VBUS_SENSE (PC10, U1 pin 64): VBUS goes through R66 10k / R67 20k
 * (C48 100 nF to GND), so 5 V gives about 3.3 V here. The divider drives
 * the pin both ways (R67 holds it low without VBUS), so the internal pull
 * is NONE. PC10 is FT (5 V tolerant, DS13560) and has no ADC channel.
 * Debounced in vbus_detect.c (VBUS_DEBOUNCE_MS). Status prints vbus=.
 * ------------------------------------------------------------------------- */
#define VBUS_SENSE_PORT         GPIOC        /* VBUS_SENSE, PC10 (LQFP64 pin 64) */
#define VBUS_SENSE_PIN          GPIO_PIN_10

/* ---------------------------------------------------------------------------
 * DRS servo PWM (50 Hz timer PWM)
 * ------------------------------------------------------------------------- */
#define DRS_PWM_PORT            GPIOA        /* DRS_PWM, PA6 = TIM3_CH1 (AF1) */
#define DRS_PWM_PIN             GPIO_PIN_6
#define DRS_TIM                 TIM3
#define DRS_TIM_CHANNEL         TIM_CHANNEL_1
#define DRS_TIM_AF              GPIO_AF1_TIM3
#define DRS_TIM_CLK_ENABLE()    __HAL_RCC_TIM3_CLK_ENABLE()

/* ---------------------------------------------------------------------------
 * Debug UART -> ST-Link V3 virtual COM port (STDC14 pins 13/14).
 * If the USART changes, also rename the IRQ handler in stm32g0xx_it.c.
 * ------------------------------------------------------------------------- */
#define DEBUG_UART              USART2
#define DEBUG_UART_IRQn         USART2_LPUART2_IRQn
#define DEBUG_UART_CLK_ENABLE() __HAL_RCC_USART2_CLK_ENABLE()
#define DEBUG_UART_TX_PORT      GPIOA        /* PA2 */
#define DEBUG_UART_TX_PIN       GPIO_PIN_2
#define DEBUG_UART_RX_PORT      GPIOA        /* PA3 */
#define DEBUG_UART_RX_PIN       GPIO_PIN_3
#define DEBUG_UART_AF           GPIO_AF1_USART2

/* ---------------------------------------------------------------------------
 * Harness UART -> J1 (main harness connector), read-only console.
 * 3.3 V TTL, each line through a 1k series resistor. The adapter must use
 * 3.3 V logic: not RS-232, not 5 V.
 *
 *   PB6 = USART1_TX (AF0), net HARNESS_UART_TX (was USB_TXD) -> J1 pin 1
 *   PB7 = USART1_RX (AF0), net HARNESS_UART_RX (was USB_RXD) <- J1 pin 16
 *   GND: J1 pin 10 and pins 18-22 (18-22 tied together; pin 17 is no-connect)
 *
 * The console only transmits. The USART receiver stays off and PB7 is kept
 * in analog mode (high impedance, input buffer off) instead of AF0, so a
 * floating or driven RX wire does nothing.
 * With HARNESS_UART_ENABLE = 0 (pdu_config.h) neither pin is configured.
 * If the USART changes, also rename the IRQ handler in stm32g0xx_it.c.
 * ------------------------------------------------------------------------- */
#define HARNESS_UART              USART1
#define HARNESS_UART_IRQn         USART1_IRQn
#define HARNESS_UART_CLK_ENABLE() __HAL_RCC_USART1_CLK_ENABLE()
#define HARNESS_UART_TX_PORT      GPIOB      /* PB6, net HARNESS_UART_TX, J1 pin 1 */
#define HARNESS_UART_TX_PIN       GPIO_PIN_6
#define HARNESS_UART_RX_PORT      GPIOB      /* PB7, net HARNESS_UART_RX, J1 pin 16 */
#define HARNESS_UART_RX_PIN       GPIO_PIN_7
#define HARNESS_UART_AF           GPIO_AF0_USART1

#endif /* BOARD_PINS_H */
