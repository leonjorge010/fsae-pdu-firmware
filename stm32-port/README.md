# STM32G0B1 PDU firmware

C firmware for the new PDU board: STM32G0B1RET6 (LQFP64), 8 MHz HSE crystal, internal FDCAN in classic CAN mode with a TCAN1044 transceiver, Infineon BTS smart high-side switches, programmed over SWD with an ST-Link (14-pin STDC14). It uses the ST STM32CubeG0 HAL and is laid out like a CubeMX project.

See the [top-level README](../README.md) for the CAN protocol, the mapping from the Arduino code and the open TODOs. The port is based on `cbu-sae-ev/c6-computer-system` (`firmware/pdu`) by Jacob Santos and Christian Kuklis. The 500 ms CAN timeout assumes `0x541` at 20 Hz, verified against the team's C6 ECU (`SendPDUControl` every 50 ms via `TIMER_CAN_SEND_MS`, in every state including ERROR).

> **Pins are placeholders.** Every MCU pin is in `Core/Inc/board_pins.h` and marked TODO, because the schematic is not finished. The build prints a warning until `BOARD_PINS_CONFIRMED` is defined. Do not flash a real board until the pins have been checked against the final schematic.

## Layout

| Path | What it is |
|---|---|
| `Core/Inc/board_pins.h` | Every MCU pin (TODO placeholders) |
| `Core/Inc/pdu_config.h` | CAN IDs and bit timing, thresholds, timings, buzzer/DRS/BSPD options |
| `Core/Src/main.c` | Clock tree and peripheral init (CubeMX style), calls the app |
| `Core/Src/stm32g0xx_hal_msp.c` | Peripheral clocks and pin muxing |
| `Core/Src/stm32g0xx_it.c` | Interrupt handlers (SysTick, debug UART) |
| `Core/Src/pdu_app.c` | Main loop: CAN in, sensors, outputs, CAN out, debug print |
| `Core/Src/pdu_logic.c` | Hardware-independent behavior (unit-tested on the PC) |
| `Core/Src/pdu_can.c` | FDCAN1: 0x541 filter, RX, TX, bus-off recovery |
| `Core/Src/pdu_sense.c` | Non-blocking ADC: LV divider and BTS IS pins |
| `Core/Src/debug_uart.c` | Optional non-blocking debug output on the ST-Link VCP |
| `Core/Src/syscalls.c` | Minimal C library stubs |
| `STM32G0B1RETX_FLASH.ld` | Linker script (512 KB flash, 144 KB SRAM) |
| `tests/test_pdu_logic.c` | Host unit tests for `pdu_logic.c` |
| `tools/fetch_hal.sh` | Downloads the pinned ST HAL/CMSIS sources into `Drivers/` |
| `CUBEMX.md` | Exact CubeMX settings to generate a matching CubeIDE project |

## Building with the Makefile

Needs `arm-none-eabi-gcc` (tested with 13.2.1, the Ubuntu `gcc-arm-none-eabi` package), GNU make, git, and a native `gcc` for the tests.

```bash
cd stm32-port
./tools/fetch_hal.sh   # once: STM32CubeG0 HAL v1.4.7, CMSIS device v1.4.5, CMSIS core 5.9.0
make                   # build/pdu.elf, build/pdu.hex, build/pdu.bin
make test              # host unit tests of the PDU logic
```

`Drivers/` and `build/` are git-ignored. Options in `pdu_config.h` and `board_pins.h` that are wrapped in `#ifndef` can be overridden without editing files, for example:

```bash
make EXTRA_DEFS="-DBUZZER_PASSIVE_PWM=1"
make EXTRA_DEFS="-DDEBUG_UART_ENABLE=0"
```

## Flashing (SWD, ST-Link)

- STM32CubeProgrammer CLI: `make flash` (runs `STM32_Programmer_CLI -c port=SWD -w build/pdu.hex -v -rst`).
- Or open `build/pdu.hex` in the STM32CubeProgrammer GUI and program over SWD.
- Or generate a CubeIDE project as described in `CUBEMX.md` and use Run/Debug.

## Debug output

With `DEBUG_UART_ENABLE = 1` (default) the firmware prints a status line twice a second on the ST-Link virtual COM port at 115200 8N1: control byte, CAN timeout, LV voltage and fault, BSPD, every output, CAN bus-off, and each BTS channel's IS voltage, load current, and fault flag. Output goes through a ring buffer drained by the UART interrupt; if the buffer is full the text is dropped, so nothing ever waits on serial and the board runs the same with or without a terminal attached. A 1 s independent watchdog is refreshed every main-loop pass and does not run while the debugger is halted.

## BSPD input on the bench

The BSPD fault input is fail-safe: active high, with a 100k pull-up to 3.3 V fitted on every PDU board (bench and car) and no internal pull (`BSPD_INTERNAL_PULLUP = 0`). There is never a pull-down, external or internal. An unplugged BSPD cable reads high = fault, so the ECU goes to ERROR and the car will not drive.

- **Testing without a BSPD:** jumper the BSPD signal pin to a PDU GND pin (or fit a dummy mating plug with the signal shorted to GND). The debug line shows `bspd=0` and PDU_DATA byte 3 is 0 (healthy).
- **Fault-path test:** remove the jumper. The debug line shows `bspd=1`, byte 3 = 1, and the ECU goes to ERROR.
- Remove the jumper once the real BSPD is connected.

Details are in the top-level README (behavior change 3) and `pdu_config.h`.

## How the build was checked

- `make` with `arm-none-eabi-gcc` 13.2.1 against the pinned ST sources: links with no warnings except the intentional placeholder-pin warning. RAM 4112 B (2.79%), FLASH 19092 B (3.64%).
- Also built with `-DBUZZER_PASSIVE_PWM=1` (same placeholder-pin warning). With `-DBOARD_PINS_CONFIRMED -Werror`: the default sources, passive PWM, and passive PWM together with debug UART off, the internal BSPD pull-up (`-DBSPD_INTERNAL_PULLUP=1`), and `-DBTS_U7_CH0_KILIS=5400`. The default build's only warning is the unconfirmed-pin warning in `board_pins.h`. `-DBSPD_FAULT_ACTIVE_HIGH=0` and `-DBSPD_INPUT_PULL=...` stop the build with an `#error`, as intended.
- `make test` passes: protocol bytes, LV scaling and hysteresis, cooling stagger and the 500 ms fail-safe (DRS closed, buzzer off, brake held, cooling on, including across the 32-bit tick wrap), buzzer off at boot and following bit 1 (other bits do not sound it), forced off on timeout while the stored bit stays set, resumed when CAN returns with the bit set (including a second timeout and a frame exactly on the 500 ms deadline, across the tick wrap), and the BTS current conversion and 3.1 V fault threshold.
- Not run on hardware yet: the board is not built, and the pins are placeholders.
