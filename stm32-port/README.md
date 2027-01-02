# STM32G0B1 PDU firmware

C firmware for the new PDU board: STM32G0B1RET6 (LQFP64), 8 MHz HSE crystal, internal FDCAN in classic CAN mode with a TCAN1044 transceiver, Infineon BTS smart high-side switches, programmed over SWD with an ST-Link (14-pin STDC14). It uses the ST STM32CubeG0 HAL and is laid out like a CubeMX project.

See the [top-level README](../README.md) for the CAN protocol, the mapping from the Arduino code and the open TODOs. The port is based on `cbu-sae-ev/c6-computer-system` (`firmware/pdu`) by Jacob Santos and Christian Kuklis. The 500 ms CAN timeout assumes `0x541` at 20 Hz, verified against the team's C6 ECU (`SendPDUControl` every 50 ms via `TIMER_CAN_SEND_MS`, in every state including ERROR).

> **PC10 `VBUS_SENSE` was added per the schematic dated 2027-01-01.** It is the only MCU pin change since Rev 0.1 of 2026-12-28. Every MCU pin is in `Core/Inc/board_pins.h`. The Makefile defines `BOARD_PINS_CONFIRMED` by default; `make BOARD_DEFS=` builds without it, and `main.c` then prints a warning. If a later schematic revision moves a pin, update `board_pins.h` and `CUBEMX.md` together. This firmware has not been run on hardware.

## Pins

Names in `code` next to a pin are the schematic net names. PC10 is net `VBUS_SENSE` on the 2027-01-01 schematic (latest 2027-01-01c).

| Function | Pin | Notes |
|---|---|---|
| FDCAN1 RX / TX | PD0 / PD1 | AF3, TCAN1044 (STB hardwired to GND) |
| BTS IN: pump, radiator fan, brake light, buzzer, battery fan, spare | PB0 `PUMP_EN`, PB1 `RADIATOR_FAN_EN`, PB11 `BRAKE_LIGHT_CMD`, PA7 `BUZZER_EN`, PB14 `BATTERY_FAN_EN`, PC6 `SPARE_LOAD_EN` | Push-pull outputs, low at boot. Buzzer PA7 = TIM14_CH1 (AF4) with `BUZZER_PASSIVE_PWM = 1` |
| BTS DEN / DSEL: U7, U8, U9 | U7: PB2 `COOLING_DIAG_EN` / PB10 `COOLING_DIAG_SEL`; U8: PB12 `AUX_DIAG_EN` / PB13 `AUX_DIAG_SEL`; U9: PC7 `BATT_FAN_DIAG_EN` / PC9 `BATT_FAN_DIAG_SEL` | DEN high, DSEL low at boot |
| LV_SENSE | PA0 = ADC1_IN0 | 100k/20k divider (/6) |
| Current sense (U7, U8, U9 IS) | PA1 = IN1 `COOLING_ISENSE`, PA4 = IN4 `AUX_ISENSE`, PA5 = IN5 `BATT_FAN_ISENSE` | 1.2 kΩ to GND |
| I_TOTAL | PC5 = ADC1_IN18 (pin 26) | INA186A4 on 0.5 mΩ, 100 mV/A, 1k + 10 nF filter |
| BSPD_FAULT_IN | PC0 (FT_a) | Active high, 100k pull-up on the board, internal pull NONE |
| Status LED | PB3 | Push-pull output, 1 Hz heartbeat |
| PGOOD | PC1 | Input, no pull (open drain, 10k pull-up to 3.3 V on the board); debug output only |
| BRAKE_PRESSED | PC8 | Input only, no pull (open-drain comparator, 10k pull-up to 3.3 V on the board); never driven as an output. A 47k series resistor may be added. Debug output only |
| VBUS_SENSE | PC10 (pin 64, FT) | Input, no pull. USB VBUS through R66 10k / R67 20k with C48 100 nF: 5 V gives about 3.3 V. High = VBUS present. Debounced; debug output and the USB gate only. See [USB VBUS sense](#usb-vbus-sense-and-the-usb-gate) |
| DRS_PWM | PA6 = TIM3_CH1 (AF1) | 50 Hz servo PWM |
| Debug UART (ST-Link VCP) | PA2 / PA3 = USART2 (AF1) | 115200 8N1 |
| Harness console TX | PB6 = USART1_TX (AF0) `HARNESS_UART_TX` (was `USB_TXD`) | 1k to J1 pin 1. Read-only console, 115200 8N1, 3.3 V TTL |
| Harness console RX | PB7 (USART1_RX on AF0, not used) `HARNESS_UART_RX` (was `USB_RXD`) | 1k to J1 pin 16. Receiver off, pin held in analog mode |
| SWD, HSE, NRST | PA13 / PA14, PF0 / PF1, PF2 | Keep free |

`CURRENT_SENSE_SIGNAL` (J1-7, J5-5) is not a PDU signal: J1-7 is a harness pass-through from the tractive current sensor to the BSPD. R65 1k taps `I_TOTAL` after the R52 1k / C46 10 nF filter; R65 is under review and may be removed. Firmware assumes PC5 / `I_TOTAL` is unloaded.

## Layout

| Path | What it is |
|---|---|
| `Core/Inc/board_pins.h` | Every MCU pin. PC10 `VBUS_SENSE` was added per the schematic dated 2027-01-01 |
| `Core/Inc/pdu_config.h` | CAN IDs and bit timing, thresholds, timings, buzzer/DRS/BSPD options |
| `Core/Src/main.c` | Clock tree and peripheral init (CubeMX style), calls the app |
| `Core/Src/stm32g0xx_hal_msp.c` | Peripheral clocks and pin muxing |
| `Core/Src/stm32g0xx_it.c` | Interrupt handlers (SysTick, debug UART, harness UART) |
| `Core/Src/pdu_app.c` | Main loop: CAN in, sensors, outputs, CAN out, debug print |
| `Core/Src/pdu_logic.c` | Hardware-independent behavior (unit-tested on the PC) |
| `Core/Src/pdu_can.c` | FDCAN1: 0x541 filter, RX, TX, bus-off recovery |
| `Core/Src/pdu_sense.c` | Non-blocking ADC: LV divider, BTS IS pins and total current |
| `Core/Src/vbus_detect.c` | Debounced USB VBUS presence (unit-tested on the PC) |
| `Core/Src/usb_gate.c` | The only place allowed to set the USB D+ pull-up; compiled out by default |
| `Core/Src/debug_uart.c` | `debug_printf` and the optional non-blocking debug output on the ST-Link VCP |
| `Core/Src/harness_uart.c` | Optional transmit-only copy of the debug output on J1 (USART1) |
| `Core/Src/syscalls.c` | Minimal C library stubs |
| `STM32G0B1RETX_FLASH.ld` | Linker script (512 KB flash, 144 KB SRAM) |
| `tests/test_pdu_logic.c` | Host unit tests for `pdu_logic.c` |
| `tests/test_vbus_usb.c` | Host unit tests for `vbus_detect.c` and `usb_gate.c` against fake USB and RCC registers |
| `tests/test_uart_console.c` | Host unit tests for `debug_uart.c` and `harness_uart.c` against a fake USART |
| `tests/stubs/` | Fake registers for the host tests |
| `tools/fetch_hal.sh` | Downloads the pinned ST HAL/CMSIS sources into `Drivers/` |
| `CUBEMX.md` | Exact CubeMX settings to generate a matching CubeIDE project |

## Building with the Makefile

Needs `arm-none-eabi-gcc` (tested with 13.2.1, the Ubuntu `gcc-arm-none-eabi` package), GNU make, git, and a native `gcc` for the tests.

```bash
cd stm32-port
./tools/fetch_hal.sh   # once: STM32CubeG0 HAL v1.4.7, CMSIS device v1.4.5, CMSIS core 5.9.0
make                   # build/pdu.elf, build/pdu.hex, build/pdu.bin
make test              # host unit tests: PDU logic, VBUS/USB gate, UART consoles
```

`Drivers/` and `build/` are git-ignored. Options in `pdu_config.h` and `board_pins.h` that are wrapped in `#ifndef` can be overridden without editing files, for example:

```bash
make EXTRA_DEFS="-DBUZZER_PASSIVE_PWM=1"
make EXTRA_DEFS="-DDEBUG_UART_ENABLE=0"      # no ST-Link VCP output
make EXTRA_DEFS="-DHARNESS_UART_ENABLE=0"    # no harness console
make EXTRA_DEFS="-DI_TOTAL_ZERO_OFFSET_MV=4"
make BOARD_DEFS=        # without BOARD_PINS_CONFIRMED (prints a warning)
```

## Flashing (SWD, ST-Link)

- STM32CubeProgrammer CLI: `make flash` (runs `STM32_Programmer_CLI -c port=SWD -w build/pdu.hex -v -rst`).
- Or open `build/pdu.hex` in the STM32CubeProgrammer GUI and program over SWD.
- Or generate a CubeIDE project as described in `CUBEMX.md` and use Run/Debug.

## Debug output

With `DEBUG_UART_ENABLE = 1` (default) the firmware prints a status line twice a second on the ST-Link virtual COM port at 115200 8N1: control byte, CAN timeout, LV voltage and fault, BSPD (debounced and raw pin), every output, CAN bus-off, each BTS channel's IS voltage, load current, and fault flag, and a third line with the total LV current, the raw PGOOD and BRAKE_PRESSED pin levels, and the debounced USB VBUS state:

```
  I_total=1233mA(raw=153) pgood=1 brake_pressed=0 vbus=0
```

Output goes through a ring buffer drained by the UART interrupt; if the buffer is full the text is dropped, so nothing ever waits on serial and the board runs the same with or without a terminal attached. A 1 s independent watchdog is refreshed every main-loop pass and does not run while the debugger is halted. The status LED on PB3 toggles every 500 ms (`STATUS_LED_TOGGLE_MS`), a 1 Hz heartbeat that stops if the main loop hangs.

## Reading the harness console

With `HARNESS_UART_ENABLE = 1` (default) every line above is also sent on USART1, which is wired to the main harness connector J1, so the PDU can be read without an ST-Link.

The USB-serial adapter must use **3.3 V logic**. The signals are raw 3.3 V TTL through 1k resistors: do not connect a 5 V or RS-232 adapter.

| Adapter | PDU | |
|---|---|---|
| RX | J1 pin 1 (`HARNESS_UART_TX`, PB6) | Required |
| GND | J1 pin 10, or any of J1 pins 18-22 (all PDU GND) | Required |
| TX | J1 pin 16 (`HARNESS_UART_RX`, PB7) | Optional, ignored by the PDU |
| VCC | Leave unconnected | |

J1 pins 18-22 are tied together on the board. Pin 17, next to them, is a no-connect: do not use it as ground.

Open the port at **115200 baud, 8N1, no flow control**, for example `picocom -b 115200 /dev/ttyUSB0`. The three status lines arrive every 500 ms; the start banner only appears at power-up or reset. Example (made-up values):

```
t=12500 ctrl=0x05 lv=12.84V lvf=0 bspd=0(pin=0) out[pump=1 rad=1 bat=1 brake=1 buzz=0 drs=0] can=ok
  IS mV/mA/flt U7[812 3687 0][640 2906 0] U8[537 299 0][0 0 0] U9[455 2066 0][0 0 0]
  I_total=9243mA(raw=1147) pgood=1 brake_pressed=1 vbus=0
```

- `ctrl=0x05` is the last PDU_CONTROL byte 0. `(timeout)` after it means no 0x541 frame for 500 ms and the fail-safe is active; without it, CAN control is active.
- `can=ok` or `can=BUS-OFF` is the state of the CAN controller, not of ECU traffic.
- `lv` / `lvf` are the battery voltage and low-voltage fault, `bspd` the debounced fault and raw pin.
- Each `[mV mA fault]` is one channel: U7 pump, radiator fan; U8 brake light, buzzer; U9 battery fan, spare.
- `vbus=1` means USB VBUS is present (debounced). It does not mean USB is connected; this firmware never connects.

**The console is transmit-only and control stays on CAN.** There are no commands. The USART1 receiver is never enabled and PB7 is held in analog mode, so nothing sent to J1 pin 16, including noise and framing or overrun errors, can reach the firmware. Transmit uses its own 512-byte ring buffer drained by the USART1 interrupt. The UART has no handshake, so it sends the same way with the cable unplugged, floating or connected. A line that does not fit is dropped whole, and neither port can cost the other a line. If USART1 fails to initialize, the PDU runs on without the console.

`HARNESS_UART_ENABLE = 0` removes all of it and leaves PB6 and PB7 in their reset state. It is independent of `DEBUG_UART_ENABLE`.

## Total current (I_TOTAL)

An INA186A4 (gain 200) across a 0.5 mΩ shunt gives 100 mV/A on PC5 (ADC1_IN18), behind a 1k + 10 nF RC filter, so it uses the same 160.5-cycle sample time as the other channels. `I(A) = raw * 33 / 4095`, about 33 A full scale (`pdu_itotal_raw_to_ma`). The amplifier can have a few mV of output offset at zero current, which is 10 mA per mV here. Measure the debug reading with every load off and set `I_TOTAL_ZERO_OFFSET_MV` (default 0, in `pdu_config.h` or `make EXTRA_DEFS="-DI_TOTAL_ZERO_OFFSET_MV=<mV>"`); readings below zero after the offset show as 0. The value is in the debug output only; PDU_DATA bytes 4-7 stay 0.

IN18 cannot go in the STM32G0's "fully configurable" ADC sequencer (its rank fields hold channels 0-14 only), so ADC1 uses the fixed sequencer, which converts in channel-number order: IN0 LV, IN1 U7, IN4 U8, IN5 U9, IN18 I_TOTAL. That is the order `pdu_sense.c` reads them in, and a `_Static_assert` in `main.c` keeps it that way.

## USB VBUS sense and the USB gate

USB VBUS reaches PC10 (net `VBUS_SENSE`, U1 pin 64) through R66 10k / R67 20k with C48 100 nF, about 3.3 V at 5 V. PC10 is a digital input with no internal pull; it has no ADC channel. `vbus_detect.c` debounces it like the BSPD input: `vbus_present` is set after `VBUS_DEBOUNCE_MS` (default 20 ms, build error outside 1-50 ms) of continuous high, and any low reading clears it at once. It is shown as `vbus=` in the debug output and is not on CAN.

**There is no USB stack and USB never connects.** With `USB_DEVICE_ENABLE = 0` (default) the USB peripheral is held in reset with its clock off, and the code that sets the D+ pull-up (`USB_DRD_FS->BCDR.DPPU`) is not compiled.

**A future USB stack must go through the gate**, `usb_connect_update()` in `usb_gate.c`. It sets DPPU only while `vbus_present` is true and clears it when VBUS goes away. The rules are in `usb_gate.h`:

- Build with `USB_DEVICE_ENABLE = 1`. On its own this still connects nothing, because the gate does nothing until a stack turns the USB clock on and releases USB from reset.
- The stack must not set DPPU itself. `HAL_PCD_Start()`, `HAL_PCD_DevConnect()` and TinyUSB's `dcd_connect()` all do, so leave those calls out or route them to the gate.
- Finish initializing the stack before `pdu_app_run()` first runs.

## BSPD input

The BSPD fault input is fail-safe: active high, with a 100k pull-up to 3.3 V fitted on every PDU board (bench and car) on the MCU side of the 10k series resistor and BAT54S clamp, and the MCU's internal pull always NONE. There is never a pull-down, external or internal, and no internal pull-up option: in parallel with the fitted 100k, the internal pull-up would put a healthy low at about 1.10 V worst case (25 kΩ minimum), above VIL max (0.99 V), so a good BSPD could read as a fault. The 100k alone gives 0.30 V. Defining `BSPD_INTERNAL_PULLUP` is a build error. An optional 10 nF from the pin to GND is recommended fitted. The pin must be 5 V-tolerant (FT), because the clamp lets it sit near 3.5 V on a fault. PC0 is FT_a on the STM32G0B1. An unplugged BSPD cable reads high = fault, so the ECU goes to ERROR and the car will not drive.

**Debounce.** The pin is read on every main-loop pass; the loop never blocks, so that is many samples per 1 ms tick. PDU_DATA byte 3 is set only after the pin has read high continuously for `BSPD_DEBOUNCE_MS` (default 20 ms, build error outside 1-50 ms; 19-20 ms in practice because of the 1 ms tick). Any low reading restarts the timer and clears byte 3 at once. The fault starts clear at boot. The debug line shows the debounced value and the raw pin as `bspd=<debounced>(pin=<raw>)`.

**Bench without a BSPD:**
- Jumper the BSPD fault pin to GND, ideally with a dummy mating plug whose signal is shorted to GND. The debug line shows `bspd=0(pin=0)` and byte 3 is 0 (healthy).
- Fault-path test: remove it. The debug line shows `pin=1` at once and `bspd=1` after the debounce; byte 3 = 1 and the ECU goes to ERROR.
- The jumper or dummy plug **must be removed before the board goes in the car**, or a real BSPD fault would never be seen.

Details are in the top-level README (behavior change 3) and `pdu_config.h`.

## How the build was checked

- `make` with `arm-none-eabi-gcc` 13.2.1 against the pinned ST sources (`BOARD_PINS_CONFIRMED` defined by default): links with no warnings. RAM 4808 B (3.26%), FLASH 20020 B (3.82%). Before VBUS sense and the USB gate were added it was RAM 4800 B, FLASH 19868 B. With `-DHARNESS_UART_ENABLE=0`: RAM 4144 B, FLASH 19684 B. With `-DUSB_DEVICE_ENABLE=1` (gate compiled in, still no stack): RAM 4808 B, FLASH 20068 B.
- Also built with `make EXTRA_DEFS="-DBOARD_PINS_CONFIRMED -Werror"` (same result), with each on/off combination of `DEBUG_UART_ENABLE` and `HARNESS_UART_ENABLE` and `-Werror`, with `-DUSB_DEVICE_ENABLE=1 -Werror`, with `-DBUZZER_PASSIVE_PWM=1 -Werror`, and with passive PWM, debug UART off and `-DI_TOTAL_ZERO_OFFSET_MV=4` with `-Werror`. `make BOARD_DEFS=` builds with only the unconfirmed-pin warning from `main.c`. `-DBSPD_FAULT_ACTIVE_HIGH=0`, `-DBSPD_INPUT_PULL=...`, any `-DBSPD_INTERNAL_PULLUP` and `BSPD_DEBOUNCE_MS` or `VBUS_DEBOUNCE_MS` outside 1-50 stop the build with an `#error`, as intended.
- `make test` passes: protocol bytes, LV scaling and hysteresis, cooling stagger and the 500 ms fail-safe (DRS closed, buzzer off, brake held, cooling on, including across the 32-bit tick wrap), buzzer off at boot and following bit 1 (other bits do not sound it), forced off on timeout while the stored bit stays set, resumed when CAN returns with the bit set (including a second timeout and a frame exactly on the 500 ms deadline, across the tick wrap), the BTS current conversion and 3.1 V fault threshold, the I_TOTAL scaling (33 A full scale, zero-offset subtraction, clamp at 0), and the BSPD debounce (clear at boot, a high glitch shorter than the debounce is not reported, sustained high reported exactly at the threshold, a low reading clears at once and restarts the timer, also across the tick wrap; also passes with `BSPD_DEBOUNCE_MS` at 1 and 50). It then tests the VBUS debounce (the same cases, plus contact bounce; also passes with `VBUS_DEBOUNCE_MS` at 1 and 50) and the USB gate with `USB_DEVICE_ENABLE` at 0 (USB held in reset, D+ pull-up never set) and 1 (D+ pull-up follows VBUS, other register bits untouched, nothing written while the USB clock is off or USB is held in reset). Last, it runs both UART drivers against a fake USART, in all four enable combinations: identical lines on both ports, ring wrap, whole lines dropped when the buffer is full with a transmitter that never drains, a stuck port not affecting the other, and received bytes and ORE/NE/FE/PE flags having no effect on the harness port.
- Not run on hardware yet. PC10 `VBUS_SENSE` was added per the schematic dated 2027-01-01; no board has been flashed.
