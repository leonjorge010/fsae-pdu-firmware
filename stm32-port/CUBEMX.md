# Generating the STM32CubeMX / STM32CubeIDE project

This folder has no `.ioc` file. CubeMX could not be run where this port was written (it needs an ST account download and a GUI), so a hand-written `.ioc` could not be checked, and one that opens with wrong or silently changed settings is worse than none. The Makefile build does not need CubeMX at all.

The steps below give exactly the settings the firmware expects, so a CubeIDE project generated from them matches `Core/Src/main.c` and `Core/Src/stm32g0xx_hal_msp.c`.

## 1. New project

- STM32CubeIDE: File > New > STM32 Project, part number **STM32G0B1RETx** (LQFP64).
- Firmware package: STM32Cube FW_G0 (V1.6.x; the Makefile build uses HAL driver v1.4.7, which ships in it).
- Targeted language C.

## 2. Pinout

PC10 `VBUS_SENSE` was added per the schematic dated 2027-01-01; it is the only MCU pin change since Rev 0.1 of 2026-12-28. Names in parentheses in the Pin column are the schematic net names. Use the pins from `Core/Inc/board_pins.h`, give each one the label shown (same name as the define without `_PORT`/`_PIN`), and update `board_pins.h` and CubeMX together if a later schematic revision moves a pin. The BSPD fault input must stay on a 5 V-tolerant (FT) pin (see the BSPD note below). This firmware has not been run on hardware.

| Function | Label | Mode | Pin (schematic net) |
|---|---|---|---|
| SWD (ST-Link, STDC14) | - | SYS > Debug: Serial Wire | PA13 / PA14 |
| 8 MHz HSE crystal | - | RCC > HSE: Crystal/Ceramic Resonator | PF0 / PF1 |
| FDCAN1 RX / TX | `CAN_RX` / `CAN_TX` | FDCAN1_RX / FDCAN1_TX | PD0 / PD1 |
| U7 IN0 water pump | `PUMP` | GPIO_Output, low | PB0 (`PUMP_EN`) |
| U7 IN1 radiator fan | `RAD_FAN` | GPIO_Output, low | PB1 (`RADIATOR_FAN_EN`) |
| U8 IN0 brake light | `BRAKE_LIGHT` | GPIO_Output, low | PB11 (`BRAKE_LIGHT_CMD`) |
| U8 IN1 buzzer | `BUZZER` | GPIO_Output, low (TIM14_CH1 if passive buzzer) | PA7 (`BUZZER_EN`) |
| U9 IN0 battery fan | `BAT_FAN` | GPIO_Output, low | PB14 (`BATTERY_FAN_EN`) |
| U9 IN1 spare | `SPARE_OUT` | GPIO_Output, low | PC6 (`SPARE_LOAD_EN`) |
| U7 DEN / DSEL | `U7_DEN` / `U7_DSEL` | GPIO_Output, DEN high, DSEL low | PB2 (`COOLING_DIAG_EN`) / PB10 (`COOLING_DIAG_SEL`) |
| U8 DEN / DSEL | `U8_DEN` / `U8_DSEL` | GPIO_Output, DEN high, DSEL low | PB12 (`AUX_DIAG_EN`) / PB13 (`AUX_DIAG_SEL`) |
| U9 DEN / DSEL | `U9_DEN` / `U9_DSEL` | GPIO_Output, DEN high, DSEL low | PC7 (`BATT_FAN_DIAG_EN`) / PC9 (`BATT_FAN_DIAG_SEL`) |
| LV divider | `LV_SENSE` | ADC1_IN0 | PA0 |
| U7 IS | `U7_IS` | ADC1_IN1 | PA1 (`COOLING_ISENSE`) |
| U8 IS | `U8_IS` | ADC1_IN4 | PA4 (`AUX_ISENSE`) |
| U9 IS | `U9_IS` | ADC1_IN5 | PA5 (`BATT_FAN_ISENSE`) |
| Total LV current (INA186A4) | `I_TOTAL` | ADC1_IN18 | PC5 (pin 26) |
| BSPD fault | `BSPD_FAULT` | GPIO_Input, no pull (100k pull-up fitted on the board; never pull-down) | PC0 |
| Status LED | `STATUS_LED` | GPIO_Output, low | PB3 |
| Power good | `PGOOD` | GPIO_Input, no pull (open drain, 10k pull-up to 3.3 V fitted on the board) | PC1 |
| Brake comparator | `BRAKE_PRESSED` | GPIO_Input only, no pull (open drain, 10k pull-up to 3.3 V fitted on the board). Never configure PC8 as an output. A 47k series resistor may be added | PC8 |
| USB VBUS sense | `VBUS_SENSE` | GPIO_Input, no pull (R66 10k / R67 20k divider and C48 100 nF on the board) | PC10 (pin 64, `VBUS_SENSE`) |
| DRS servo PWM | `DRS_PWM` | TIM3_CH1 (AF1) | PA6 |
| Debug UART TX / RX (ST-Link VCP) | `DEBUG_UART_TX` / `DEBUG_UART_RX` | USART2_TX / USART2_RX | PA2 / PA3 |
| Harness console TX (J1 pin 1) | `HARNESS_UART_TX` | USART1_TX (AF0) | PB6 (`HARNESS_UART_TX`) |
| Harness console RX (J1 pin 16) | `HARNESS_UART_RX` | GPIO_Analog, no pull (receiver not used) | PB7 (`HARNESS_UART_RX`) |

`CURRENT_SENSE_SIGNAL` (J1-7, J5-5) is not a PDU signal: J1-7 is a harness pass-through from the tractive current sensor to the BSPD. R65 1k taps `I_TOTAL` after the R52 1k / C46 10 nF filter; R65 is under review and may be removed. Firmware assumes PC5 / `I_TOTAL` is unloaded. Do not assign an MCU pin to `CURRENT_SENSE_SIGNAL`.

The TCAN1044 STB pin is hardwired to GND (always normal mode). Do not assign an MCU pin to it.

PB6 / PB7 go to J1 through 1k resistors (previously nets USB_TXD / USB_RXD). J1 ground is pin 10 and pins 18-22; pin 17 is a no-connect. The adapter must use 3.3 V logic. The harness console only transmits, so PB7 stays analog. If CubeMX insists on assigning PB7 as USART1_RX, that is harmless as long as the USART1 data direction is Transmit Only. With `HARNESS_UART_ENABLE = 0`, leave USART1 and both pins unassigned.

Load outputs (pump, fans, brake, buzzer, spare) and every DSEL pin: push-pull, no pull, low speed, initial level **Low**. Every DEN pin: same settings, initial level **High** (current sense enabled, DSEL on channel 0).

BSPD fault input: GPIO pull = **No pull-up and no pull-down**. Every board has a 100k pull-up to 3.3 V fitted on the MCU side of the 10k series resistor and BAT54S clamp (plus an optional 10 nF to GND, recommended fitted), so a disconnected BSPD cable reads high, which is a fault (fail-safe). The pin must be **5 V-tolerant (FT)**: the clamp lets the input sit near 3.5 V on a fault. PC0 is FT_a on the STM32G0B1 (LQFP64 pin 13), so it meets that rule. Debouncing is in firmware (`BSPD_DEBOUNCE_MS`); do not add an EXTI or input filter in CubeMX. Never pick "Pull-up": in parallel with the fitted 100k, a healthy low can sit at about 1.1 V, above VIL (see `pdu_config.h`). Never pick "Pull-down": against the 100k pull-up it holds an unplugged input low, which reads as healthy.

PC8 `BRAKE_PRESSED`: GPIO_Input only. Never configure PC8 as an output. A 47k series resistor may be added on this net.

PC10 `VBUS_SENSE`: GPIO_Input, no pull. Debouncing is in firmware (`VBUS_DEBOUNCE_MS`); do not add an EXTI or input filter in CubeMX.

## 3. System core

- **SYS**: Debug = Serial Wire. Timebase source = SysTick. Tick *on*: "UCPD1/UCPD2 dead battery signals disabled" (frees PA8, PB15, PD0, PD2; the code calls `HAL_SYSCFG_StrobeDBattpinsConfig` in `HAL_MspInit`).
- **RCC**: High Speed Clock (HSE) = Crystal/Ceramic Resonator.

## 4. Clock configuration

- Input frequency 8 MHz, PLL source mux = HSE.
- PLLM = /1, PLLN = x16, PLLR = /2 (PLLP /2, PLLQ /2 unused).
- System clock mux = PLLCLK, so SYSCLK = HCLK = 64 MHz.
- AHB prescaler /1, APB prescaler /1, so PCLK1 and the timer clocks are 64 MHz.
- FDCAN clock mux = **PCLK1** (64 MHz).
- ADC clock mux = **SYSCLK**.

## 5. Peripherals

**FDCAN1** (classic CAN, 500 kbps, sample point 87.5 %; no NVIC, the code polls)

| Setting | Value |
|---|---|
| Clock divider | Divide kernel clock by 1 |
| Frame format | Classic mode |
| Mode | Normal mode |
| Auto retransmission | Enable |
| Transmit pause | Disable |
| Protocol exception | Disable |
| Nominal prescaler | 4 |
| Nominal sync jump width | 4 |
| Nominal time seg1 | 27 |
| Nominal time seg2 | 4 |
| Data prescaler / SJW / seg1 / seg2 | 1 / 1 / 1 / 1 (unused in classic mode) |
| Std filters nbr | 1 |
| Ext filters nbr | 0 |
| Tx FIFO queue mode | FIFO mode |

The 0x541 filter, global reject and `HAL_FDCAN_Start` are done in `pdu_can_start()`.

**ADC1** (no DMA, no NVIC; the code collects results without blocking)

| Setting | Value |
|---|---|
| Clock prescaler | Asynchronous clock mode divided by 4 (16 MHz) |
| Resolution | 12 bits |
| Data alignment | Right |
| Sequencer | **Sequencer not fully configurable** (scan direction forward) |
| Continuous / discontinuous conversion | Disabled / Disabled |
| DMA continuous requests | Disabled |
| End of conversion selection | End of single conversion |
| Overrun behaviour | Overrun data preserved |
| Low power auto wait | **Enabled** |
| Low power auto power off | Disabled |
| Sampling time common 1 and 2 | **160.5 cycles** (longest) |
| Oversampling | Disabled |
| Trigger frequency mode | High frequency |
| Number of conversions | 5 (in this mode, the number of enabled channels) |
| External trigger | Regular conversion launched by software |
| Channels (conversion order 1-5) | IN0 LV_SENSE / IN1 U7_IS / IN4 U8_IS / IN5 U9_IS / IN18 I_TOTAL, each sampling time common 1 |

Order matters: `pdu_sense.c` expects LV first, then U7, U8, U9, then I_TOTAL fifth. The "fully configurable" sequencer cannot be used: its rank fields only hold channels 0-14, so IN18 (I_TOTAL) does not fit. The fixed sequencer converts the enabled channels in ascending channel number, which gives exactly that order. `main.c` has a `_Static_assert` that fails the build if a pin change breaks it. The 160.5-cycle sample time also suits the 1k + 10 nF RC filter on I_TOTAL.

**TIM3** (DRS servo, 50 Hz): Channel 1 = PWM Generation CH1, prescaler 63 (1 MHz, 1 tick = 1 us), counter up, period 19999, auto-reload preload Enable, PWM mode 1, pulse 1000, polarity High.

**TIM14** (only with `BUZZER_PASSIVE_PWM = 1`): Channel 1 = PWM Generation CH1 on the buzzer pin, prescaler 63, period `1000000 / BUZZER_PWM_FREQ_HZ - 1` (499 for 2 kHz), auto-reload preload Enable, PWM mode 1, pulse 0. Leave the pin a GPIO output, initial level low. The firmware connects it to TIM14 only while the buzzer is on, and drives it low again when the buzzer turns off (boot, bit clear, or CAN timeout). Do not also call `HAL_TIM_PWM_Start` on this timer from `main`.

**USART2** (debug output to the ST-Link VCP): Asynchronous, 115200 baud, 8 bits, no parity, 1 stop bit, no flow control. NVIC: enable "USART2 + LPUART2 global interrupt", priority 3.

**USART1** (read-only harness console on J1, only with `HARNESS_UART_ENABLE = 1`): Asynchronous, 115200 baud, 8 bits, no parity, 1 stop bit, no flow control, **Data Direction = Transmit Only**. No DMA. NVIC: enable "USART1 global interrupt", priority 3. Do not enable the receiver or call any `HAL_UART_Receive` function on it.

**USB:** leave it off, with PA11 / PA12 unassigned. There is no USB stack, and `usb_gate_init()` holds the peripheral in reset. A future stack must connect only through `usb_connect_update()` (rules in `usb_gate.h`), so do not let generated code call `HAL_PCD_Start()`.

**IWDG:** leave it off in CubeMX. `main.c` starts it (prescaler /32, reload 999, about 1 s at the 32 kHz LSI, window disabled), refreshes it every loop, and freezes it while the debugger is halted. A second CubeMX init would fight that.

## 6. Project manager

- Toolchain/IDE: STM32CubeIDE.
- After generating, add `BOARD_PINS_CONFIRMED` under Project > Properties > C/C++ Build > Settings > MCU GCC Compiler > Preprocessor > Define symbols (the Makefile defines it by default; without it `main.c` prints a warning).
- Code generator: leave "Generate peripheral initialization as a pair of .c/.h files" **off** (keeps the single `main.c` layout used here) and keep "Keep User Code when re-generating" on.

## 7. After generating

1. Copy these files from this folder into the generated project:
   - `Core/Inc`: `board_pins.h`, `pdu_config.h`, `pdu_logic.h`, `pdu_app.h`, `pdu_can.h`, `pdu_sense.h`, `vbus_detect.h`, `usb_gate.h`, `debug_uart.h`, `harness_uart.h`
   - `Core/Src`: `pdu_logic.c`, `pdu_app.c`, `pdu_can.c`, `pdu_sense.c`, `vbus_detect.c`, `usb_gate.c`, `debug_uart.c`, `harness_uart.c`
2. The firmware names its handles by role. Map them to CubeMX's names in `main.h`, inside `USER CODE BEGIN EM`:

   ```c
   #include "board_pins.h"
   #include "pdu_config.h"
   extern ADC_HandleTypeDef   hadc1;
   extern FDCAN_HandleTypeDef hfdcan1;
   extern TIM_HandleTypeDef   htim3;
   extern UART_HandleTypeDef  huart1;
   extern UART_HandleTypeDef  huart2;
   #define htim_drs    htim3
   #define huart_debug huart2
   #define huart_harness huart1
   /* only with BUZZER_PASSIVE_PWM = 1: */
   /* extern TIM_HandleTypeDef htim14; #define htim_buzzer htim14 */
   ```

   and make sure the generated `hadc1`, `hfdcan1`, `htim3`, `huart1`, `huart2` definitions in `main.c` are not `static`.
3. In the generated `main.c`: `#include "pdu_app.h"` in `USER CODE BEGIN Includes`, call `pdu_app_init();` in `USER CODE BEGIN 2` and `pdu_app_run();` in `USER CODE BEGIN 3`. Add `HAL_ADCEx_Calibration_Start(&hadc1);` in `USER CODE BEGIN ADC1_Init 2`.
4. In the generated `stm32g0xx_it.c`, inside `USART2_LPUART2_IRQHandler`, call `debug_uart_irq_handler();` in `USER CODE BEGIN USART2_LPUART2_IRQn 0` and `return;` before the generated `HAL_UART_IRQHandler` call (the debug output does its own non-blocking transmit). Do the same in `USART1_IRQHandler` with `harness_uart_irq_handler();`. Add `#include "debug_uart.h"` and `#include "harness_uart.h"` in its includes section. The generated `MX_USART1_UART_Init` calls `Error_Handler()` if init fails; the Makefile build instead disables `USART1_IRQn` and carries on, so the console can never stop the PDU. Make the same change there.
5. Build, then compare the result against the Makefile build in this folder.
