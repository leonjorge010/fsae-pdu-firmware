/*
 * pdu_config.h - protocol constants and tunable behavior for the PDU.
 *
 * Pins live in board_pins.h. This header is also compiled by the host
 * unit tests, so keep it free of HAL calls. Settings wrapped in #ifndef can
 * also be overridden from the command line, e.g.
 *   make EXTRA_DEFS="-DBUZZER_PASSIVE_PWM=1"
 */
#ifndef PDU_CONFIG_H
#define PDU_CONFIG_H

/* ---------------------------------------------------------------------------
 * CAN protocol. Must stay byte-for-byte identical to the original Arduino
 * PDU so the board drops into the car. Classic CAN, 500 kbps, 11-bit IDs.
 * ------------------------------------------------------------------------- */
#define PDU_CONTROL_ID          0x541u  /* ECU -> PDU */
#define PDU_DATA_ID             0x540u  /* PDU -> ECU */
#define PDU_DATA_PERIOD_MS      100u    /* 10 Hz */

/* PDU_CONTROL byte 0 bits */
#define CTRL_BIT_BRAKE_LIGHT    0x01u
#define CTRL_BIT_BUZZER         0x02u
#define CTRL_BIT_COOLING        0x04u
#define CTRL_BIT_DRS            0x08u

/* FDCAN nominal bit timing: kernel clock = PCLK1 = 64 MHz.
 * 64 MHz / 4 = 16 MHz time quantum clock, 1 + 27 + 4 = 32 tq per bit
 * -> 500 kbps, sample point 87.5 %. */
#define CAN_NOMINAL_PRESCALER   4u
#define CAN_NOMINAL_TSEG1       27u
#define CAN_NOMINAL_TSEG2       4u
#define CAN_NOMINAL_SJW         4u

/* ---------------------------------------------------------------------------
 * Fail-safe: if no PDU_CONTROL frame arrives for this long, cooling is
 * forced on, DRS is forced to the closed pulse, and the buzzer is forced
 * off. The brake light keeps its last command, because a hardware
 * comparator can also turn it on. The next 0x541 resumes normal control.
 * ------------------------------------------------------------------------- */
/* Assumes 0x541 at 20 Hz. Verified against the team's C6 ECU (SendPDUControl
 * every 50 ms via TIMER_CAN_SEND_MS, in all states including ERROR), so
 * 500 ms is about 10 missed frames. */
#define PDU_CONTROL_TIMEOUT_MS  500u

/* ---------------------------------------------------------------------------
 * LV battery voltage: 100k / 20k divider (x6) into a 12-bit ADC at 3.3 V.
 * V = raw / 4095 * 3.3 * 6. Reported to the ECU in centivolts (V x 100).
 * ------------------------------------------------------------------------- */
#define ADC_FULL_SCALE          4095u
#define ADC_VREF_MV             3300u
#define LV_DIVIDER_RATIO        6u      /* (100k + 20k) / 20k */
#define LV_FAULT_SET_CV         1150u   /* fault sets below 11.50 V */
#define LV_FAULT_CLEAR_CV       1180u   /* fault clears above 11.80 V */
#define LV_AVERAGE_SAMPLES      8u      /* moving average over 8 ADC sequences */

/* ---------------------------------------------------------------------------
 * Total LV current (I_TOTAL, ADC1_IN18). Read only; debug output, not CAN.
 * INA186A4 (gain 200) on a 0.5 mOhm shunt = 100 mV/A into the 12-bit ADC
 * at 3.3 V: I(A) = raw * 33 / 4095, about 33 A full scale.
 * I_TOTAL_ZERO_OFFSET_MV is the amplifier output at zero load. After the
 * raw count is scaled to mA, the firmware subtracts 10 mA per offset mV
 * (100 mV/A). The INA186 output offset can be a few mV, so measure it
 * with every load off and set it per board. Results below zero read as 0.
 * ------------------------------------------------------------------------- */
#define I_TOTAL_MV_PER_A        100u    /* 0.5 mOhm x 200 */
#define I_TOTAL_FULL_SCALE_MA   (ADC_VREF_MV * 1000u / I_TOTAL_MV_PER_A)   /* 33000 */
#ifndef I_TOTAL_ZERO_OFFSET_MV
#define I_TOTAL_ZERO_OFFSET_MV  0       /* calibrate on the bench */
#endif

/* ADC1 sequence length: LV, U7 IS, U8 IS, U9 IS, I_TOTAL. MX_ADC1_Init
 * and pdu_sense.c both use this so the conversion buffer cannot go out
 * of bounds if one side is edited alone. */
#define ADC_SEQ_LEN             5u

/* ADC sequence period (LV, the three BTS IS pins, and I_TOTAL). */
#define SENSE_PERIOD_MS         10u
/* If one sequence never finishes, drop it and try again. */
#define ADC_SEQUENCE_TIMEOUT_MS 20u

/* Independent watchdog, clocked from LSI (nominal 32 kHz, not the HSE).
 * Timeout = (reload + 1) * prescaler / LSI ≈ IWDG_TIMEOUT_MS.
 * The main loop refreshes it every pass. A hung loop resets the MCU. */
#define IWDG_TIMEOUT_MS         1000u
#define IWDG_LSI_HZ             32000u
#define IWDG_PRESCALER_DIV      32u
#define IWDG_RELOAD_VALUE       ((IWDG_TIMEOUT_MS * (IWDG_LSI_HZ / IWDG_PRESCALER_DIV)) / 1000u - 1u)

/* ---------------------------------------------------------------------------
 * BTS current sense (IS pins). Read only; not sent on CAN.
 * Each IS pin has BTS_IS_RSENSE_OHMS to GND.
 *   I_load_mA = V_IS_mV * kILIS / BTS_IS_RSENSE_OHMS
 * The per-channel kILIS values are the calibration factors. They default
 * to the datasheet typicals and can be overridden one channel at a time.
 * U7/U9 BTS7008-2EPA: 5450 typ, about 0.22 V/A, so 3.3 V is about 15 A.
 * U8 BTS7200-2EPA: 670 typ, about 1.79 V/A, so 3.3 V is about 1.8 A.
 * V_IS above BTS_IS_FAULT_MV is a channel fault (short, overcurrent, or
 * overtemperature). The fault current drives IS past 3.3 V and a BAT54S
 * clamps it, so that reading is not a load current.
 * After a DEN or DSEL change, wait BTS_IS_SETTLE_US before sampling.
 * ------------------------------------------------------------------------- */
#define BTS_IS_RSENSE_OHMS      1200u
#define BTS7008_KILIS_TYP       5450u
#define BTS7200_KILIS_TYP       670u
#define BTS_IS_FAULT_MV         3100u   /* strictly above 3.1 V */
#define BTS_IS_SETTLE_US        100u    /* placeholder; confirm on the bench */

#ifndef BTS_U7_CH0_KILIS
#define BTS_U7_CH0_KILIS        BTS7008_KILIS_TYP  /* pump */
#endif
#ifndef BTS_U7_CH1_KILIS
#define BTS_U7_CH1_KILIS        BTS7008_KILIS_TYP  /* radiator fan */
#endif
#ifndef BTS_U8_CH0_KILIS
#define BTS_U8_CH0_KILIS        BTS7200_KILIS_TYP  /* brake light */
#endif
#ifndef BTS_U8_CH1_KILIS
#define BTS_U8_CH1_KILIS        BTS7200_KILIS_TYP  /* buzzer */
#endif
#ifndef BTS_U9_CH0_KILIS
#define BTS_U9_CH0_KILIS        BTS7008_KILIS_TYP  /* battery fan */
#endif
#ifndef BTS_U9_CH1_KILIS
#define BTS_U9_CH1_KILIS        BTS7008_KILIS_TYP  /* spare */
#endif

/* ---------------------------------------------------------------------------
 * BSPD fault input: active high (pin high = fault, sets PDU_DATA byte 3
 * bit 0). The BSPD FAULT output is open drain (2N7002, 10k pull-up to the
 * BSPD's 5 V): low when good, high on a fault. On the PDU it goes through
 * a 10k series resistor and a BAT54S clamp to 3.3 V. Every PDU board has
 * a 100k pull-up to 3.3 V fitted on the MCU side of the series resistor
 * and clamp, and never a pull-down, so an unplugged cable reads high =
 * fault: the ECU goes to ERROR and the car will not drive (fail-safe).
 * An optional 10 nF from the pin to GND (recommended fitted) filters
 * noise; with the 100k it rises in about 1 ms, well inside the debounce.
 * The clamp lets the pin sit near 3.5 V on a fault, so the BSPD input
 * must be a 5 V-tolerant (FT) pin.
 *
 * Bench without a BSPD: jumper the BSPD fault pin to GND, ideally with a
 * dummy mating plug whose signal is shorted to GND. That reads healthy;
 * removing it tests the fault path. The jumper or dummy plug MUST be
 * removed before the board goes in the car, or a real BSPD fault would
 * never be seen.
 *
 * Debounce: the pin is read on every main-loop pass. The loop never
 * blocks, so that is many samples per 1 ms HAL tick. A fault is reported
 * only after the pin has read high continuously for BSPD_DEBOUNCE_MS (the
 * 1 ms tick makes the effective time BSPD_DEBOUNCE_MS - 1 to
 * BSPD_DEBOUNCE_MS). Any low sample restarts the timer and clears the
 * fault at once. The fault starts cleared at boot. Limited to 1..50 ms so
 * the added fault latency stays under half the 100 ms PDU_DATA period.
 *
 * The pin is always a GPIO input with the internal pull NONE; the fitted
 * external 100k does the pull-up. A healthy low is then
 * 3.3 V * 10k / (10k + 100k) = 0.30 V, under VIL max (0.3 * VDD = 0.99 V
 * at 3.3 V). There is no internal pull-up option: in parallel with the
 * 100k, the STM32G0 internal pull-up (25/40/55 kΩ min/typ/max, DS13560)
 * would put a healthy low at about 1.10 V worst case, above VIL max, so
 * a good BSPD could read as a fault. Defining BSPD_INTERNAL_PULLUP is a
 * build error.
 *
 * The internal pull must never be a pull-down: against the 100k pull-up
 * it would hold an unplugged input near 0.9 V, which reads low (healthy),
 * so a disconnected BSPD would let the car drive. Active low is rejected
 * for the same reason.
 * ------------------------------------------------------------------------- */
#ifndef BSPD_FAULT_ACTIVE_HIGH
#define BSPD_FAULT_ACTIVE_HIGH  1       /* high = fault; must stay 1 */
#endif
#if !BSPD_FAULT_ACTIVE_HIGH
#error "BSPD input must be active high: with the pull-up, active low makes an unplugged BSPD read healthy"
#endif

#ifdef BSPD_INTERNAL_PULLUP
#error "BSPD_INTERNAL_PULLUP was removed: with the fitted 100k, the internal pull-up puts a healthy low at ~1.1 V worst case, above VIL max (0.99 V)"
#endif
#ifdef BSPD_INPUT_PULL
#error "BSPD_INPUT_PULL is fixed at GPIO_NOPULL (external 100k pull-up; a pull-down is not allowed)"
#endif
#define BSPD_INPUT_PULL         GPIO_NOPULL

#ifndef BSPD_DEBOUNCE_MS
#define BSPD_DEBOUNCE_MS        20u     /* high this long before a fault is reported */
#endif
#if (BSPD_DEBOUNCE_MS < 1) || (BSPD_DEBOUNCE_MS > 50)
#error "BSPD_DEBOUNCE_MS must be 1..50"
#endif

/* ---------------------------------------------------------------------------
 * USB VBUS sense (PC10 VBUS_SENSE, see board_pins.h), debounced like the BSPD input:
 * present only after VBUS_DEBOUNCE_MS of continuous high, cleared by any
 * low sample. Debug output and the USB gate only; not on CAN. Limited to
 * 1..50 ms, well inside the 100 ms USB allows from VBUS to attach.
 * ------------------------------------------------------------------------- */
#ifndef VBUS_DEBOUNCE_MS
#define VBUS_DEBOUNCE_MS        20u
#endif
#if (VBUS_DEBOUNCE_MS < 1) || (VBUS_DEBOUNCE_MS > 50)
#error "VBUS_DEBOUNCE_MS must be 1..50"
#endif

/* ---------------------------------------------------------------------------
 * USB device. There is no USB stack, so this stays 0: the USB peripheral is
 * held in reset and nothing can set the D+ pull-up. 1 compiles in the gate
 * that connects only while VBUS is present; a future stack must go through
 * it (rules in usb_gate.h).
 * ------------------------------------------------------------------------- */
#ifndef USB_DEVICE_ENABLE
#define USB_DEVICE_ENABLE       0
#endif

/* ---------------------------------------------------------------------------
 * Cooling: water pump, radiator fan and battery fan start in this order,
 * one stage every COOLING_STAGGER_MS, to spread the inrush current.
 * ------------------------------------------------------------------------- */
#define COOLING_STAGGER_MS      100u

/* ---------------------------------------------------------------------------
 * Ready-to-drive buzzer: on while PDU_CONTROL bit 1 is set, off when it is
 * clear. The ECU times the 2 s sound (EV.9.7.2 requires 1 to 3 s) by
 * clearing the bit itself. A CAN timeout forces the buzzer off.
 * BUZZER_PASSIVE_PWM = 0: BTS channel fully on (active buzzer, default).
 * BUZZER_PASSIVE_PWM = 1: square wave at BUZZER_PWM_FREQ_HZ on the BTS IN
 * pin for a passive buzzer (the pin must be a timer channel). The wave is
 * started when the output turns on and stopped when it turns off; the pin
 * is held low at boot, while the bit is clear, and during a CAN timeout.
 * ------------------------------------------------------------------------- */
#ifndef BUZZER_PASSIVE_PWM
#define BUZZER_PASSIVE_PWM      0       /* TODO: confirm buzzer type */
#endif
#ifndef BUZZER_PWM_FREQ_HZ
#define BUZZER_PWM_FREQ_HZ      2000u   /* TODO: buzzer resonant frequency */
#endif

/* ---------------------------------------------------------------------------
 * DRS servo: 50 Hz PWM, pulse width set directly in microseconds.
 * TODO: tune DRS_PULSE_CLOSED_US / DRS_PULSE_OPEN_US on the car. The
 * original Arduino code never worked out the angles (FIXME) and, through
 * Servo's 544-2400 us range, actually produced about 544 us and 1100 us.
 * ------------------------------------------------------------------------- */
#define DRS_PWM_PERIOD_US       20000u  /* 50 Hz */
#ifndef DRS_PULSE_CLOSED_US
#define DRS_PULSE_CLOSED_US     1000u
#endif
#ifndef DRS_PULSE_OPEN_US
#define DRS_PULSE_OPEN_US       1300u
#endif
#define DRS_PULSE_MIN_US        500u    /* clamp limits */
#define DRS_PULSE_MAX_US        2500u

/* ---------------------------------------------------------------------------
 * Debug UART (ST-Link VCP). Output is optional and never blocks: text that
 * does not fit in the buffer is dropped.
 * ------------------------------------------------------------------------- */
#ifndef DEBUG_UART_ENABLE
#define DEBUG_UART_ENABLE       1
#endif
#define DEBUG_UART_BAUD         115200u
#define DEBUG_UART_BUFFER_SIZE  512u
#define DEBUG_PRINT_PERIOD_MS   500u

/* ---------------------------------------------------------------------------
 * Harness console (USART1 on J1, see board_pins.h): a transmit-only copy of
 * every debug line. Same drop-when-full rule, separate buffer. The receiver
 * is never enabled. 0 removes it and leaves PB6 / PB7 in their reset state.
 * The buffer size must be a power of two.
 * ------------------------------------------------------------------------- */
#ifndef HARNESS_UART_ENABLE
#define HARNESS_UART_ENABLE     1
#endif
#define HARNESS_UART_BAUD       115200u
#define HARNESS_UART_BUFFER_SIZE 512u

/* The status lines are formatted if at least one port prints them. */
#define DEBUG_PRINT_ENABLE      (DEBUG_UART_ENABLE || HARNESS_UART_ENABLE)

/* Status LED heartbeat: toggled every STATUS_LED_TOGGLE_MS, so 500 ms
 * gives a 1 Hz blink while the main loop is running. */
#define STATUS_LED_TOGGLE_MS    500u

#endif /* PDU_CONFIG_H */
