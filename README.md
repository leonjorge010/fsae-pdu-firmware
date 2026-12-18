# fsae-pdu-firmware

Firmware for the power distribution unit (PDU) of the CBU Lancers Electric Racing Formula SAE EV. The PDU receives commands from the ECU over CAN, switches the low-voltage loads (brake light, ready-to-drive buzzer, cooling pump and fans, DRS servo), and reports LV battery voltage and the BSPD fault back to the ECU.

| Folder | Contents |
|---|---|
| [`original-arduino/`](original-arduino/) | The original Arduino PDU code, kept verbatim for reference |
| [`stm32-port/`](stm32-port/) | The port to the new STM32G0B1RET6 PDU board (C, STM32CubeG0 HAL) |

## Credits

The original PDU firmware was written by **Jacob Santos** and **Christian Kuklis** (CBU Lancers Electric Racing, California Baptist University). The STM32 port keeps their CAN protocol and behavior, with the changes listed below.

## CAN protocol

Classic CAN, 500 kbps, 11-bit identifiers. This is byte-for-byte the same protocol as the Arduino PDU, so the new board drops into the car without ECU changes.

| ID | Name | Direction | Rate | Byte | Meaning |
|---|---|---|---|---|---|
| `0x541` | PDU_CONTROL | ECU to PDU | sent by the ECU | 0, bit 0 | Brake light |
| | | | | 0, bit 1 | Buzzer (ready-to-drive sound) |
| | | | | 0, bit 2 | Cooling: water pump, radiator fan, battery fan |
| | | | | 0, bit 3 | DRS open |
| | | | | 1-7 | Unused |
| `0x540` | PDU_DATA | PDU to ECU | 10 Hz | 0-1 | LV battery voltage x 100, little-endian (1234 = 12.34 V) |
| | | | | 2 | LV fault (0 = OK, 1 = low voltage) |
| | | | | 3 | BSPD fault (0 = OK, 1 = fault) |
| | | | | 4-7 | Always 0 |

Bytes 4-7 of PDU_DATA could later carry the BTS current-sense readings, but that needs a matching ECU change, so they stay zero for now (TODO in `pdu_logic.c`).

## Original to new mapping

| Original Arduino | STM32 port |
|---|---|
| `pdu.ino` `setup()` / `loop()` | `Core/Src/main.c` (clock and peripheral init) and `Core/Src/pdu_app.c` (main loop) |
| `pins.h` (Arduino Mega pin numbers) | `Core/Inc/board_pins.h` (all pins in one file, TODO placeholders) and the CubeMX settings in `CUBEMX.md` |
| `canbus.h`: MCP2515 over SPI (`CAN_CS`, `CAN_INT`) | `Core/Src/pdu_can.c`: internal FDCAN1 in classic mode with a TCAN1044 transceiver, hardware filter for 0x541 only |
| `brake.h`: `BRAKE_LIGHT_PWM` | U8 BTS7200-2EPA IN0, `pdu_logic.c` |
| `buzzer.h`: `BUZZER_PWM`, `analogWrite(76)` | U8 BTS7200-2EPA IN1, `pdu_logic.c` (`step_buzzer`) |
| `fan.h`: `COOLING_RELAY` | U7 BTS7008-2EPA: IN0 water pump, IN1 radiator fan, `pdu_logic.c` (`step_cooling`) |
| `fan.h`: `BATTERY_FAN_RELAY` | U9 BTS7008-2EPA IN0 battery fan (U9 IN1 is a spare, held off) |
| `drs.h`: Arduino `Servo` on `DRS_PWM` | TIM3 channel 1, 50 Hz PWM set in microseconds, `pdu_drs_pulse_us()` |
| `lvsensor.h`: `analogRead(A0)`, 10-bit, `raw / 1023 * 15` | `pdu_sense.c` (ADC1, 12-bit) and `pdu_logic.c` (`raw / 4095 * 3.3 * 6`, hysteresis) |
| `bspd.h`: `digitalRead(BSPD_FAULT_PIN)` | `pdu_app.c` (`read_bspd_fault`), polarity and pull in `pdu_config.h` |
| `Serial` prints, `printFrame()` every loop | `debug_uart.c`: optional, non-blocking, status line twice a second on the ST-Link VCP |
| (none) | `pdu_sense.c`: BTS IS current-sense pins read on the ADC (not sent on CAN) |

## Behavior changes

1. **No blocking on serial.** The original waited in `setup()` until a USB serial port was opened (`while (!Serial) {}`) and printed on every loop. Debug output is now optional (`DEBUG_UART_ENABLE`) and never blocks; text is dropped if the buffer is full.
2. **LV voltage.** 100k/20k divider (x6) into a 12-bit ADC at 3.3 V: V = raw / 4095 x 3.3 x 6 (19.8 V full scale), sampled with the longest ADC sample time (160.5 cycles) and averaged over 8 readings. The fault now has hysteresis: it sets below 11.5 V and clears above 11.8 V (the original used one 11.5 V threshold). The value sent on CAN is rounded rather than truncated.
3. **BSPD fault.** Still an active-high GPIO input (10k series resistor, BAT54S clamp, 100k pull-down). Polarity (`BSPD_FAULT_ACTIVE_HIGH`) and internal pull (`BSPD_INPUT_PULL`) are config defines.
4. **Brake light.** Bit 0 switches the U8 brake channel on and off, as before. A hardware brake-pressure comparator on the board can also turn the brake light on, independent of the MCU.
5. **Cooling.** Bit 2 now turns on three outputs, staggered about 100 ms apart to spread the inrush current: water pump, then radiator fan, then battery fan. They turn off together. **Fail-safe:** if no 0x541 frame arrives for 500 ms (including right after power-up), cooling is forced on until the ECU is heard again. Other outputs keep their last commanded state.
6. **Buzzer.** Bit 1 gives one 2 s ready-to-drive sound (EV.9.7.2 requires 1 to 3 s). It re-arms only after the bit clears, plays the full 2 s even if the bit drops early, and toggling the bit during the sound cannot restart or stretch it. The BTS channel is driven fully on instead of the original `analogWrite(76)` (about 30 % PWM). If the buzzer turns out to be a passive one, set `BUZZER_PASSIVE_PWM = 1` to drive a square wave at `BUZZER_PWM_FREQ_HZ` instead.
7. **DRS.** Bit 3 selects open or closed. A 50 Hz timer PWM is set directly in microseconds: 1000 us closed and 1300 us open by default (`DRS_PULSE_CLOSED_US`, `DRS_PULSE_OPEN_US`), clamped to 500-2500 us. **These need tuning on the car.** The original DRS code was never finished (it had a FIXME): it mapped "30 %" to 54 degrees and, through the Arduino `Servo` library's 544-2400 us range, actually produced about 544 us closed and 1100 us open.
8. **Overflow-safe timing.** Every interval check is `now - last >= interval` on the 32-bit millisecond tick, which stays correct when the counter wraps after about 49.7 days. The original `millis() >= last + interval` checks break at the wrap, and its CAN send could burst to catch up after a stall.
9. **CAN robustness.** Only 0x541 data frames are accepted (hardware filter). Bytes past a short frame's length read as 0 instead of stale data. A full TX FIFO skips that 100 ms frame instead of blocking, and the controller restarts by itself after bus-off. The original retried CAN init forever in `setup()`.
10. **Current sense.** The BTS IS pins are read on the ADC (DEN on, DSEL alternating between the two channels of each device) and shown on the debug output. They are not sent on CAN.

## Open TODOs

- **Final pins.** Every MCU pin in `stm32-port/Core/Inc/board_pins.h` (and in the CubeMX settings) is a placeholder, because the schematic is not finished. Update both from the final schematic, then build with `-DBOARD_PINS_CONFIRMED` to remove the warning. Also confirm whether the TCAN1044 STB pin and the BTS DEN/DSEL pins are MCU-driven or hardwired (`BOARD_HAS_CAN_STB`, `BOARD_HAS_BTS_DIAG_CTRL`).
- **BSPD signal voltage.** Jorge will measure on the car whether the BSPD fault signal is 5 V or 12 V. Check the 10k series resistor and BAT54S clamp suit that voltage, and confirm the polarity (`BSPD_FAULT_ACTIVE_HIGH`).
- **DRS pulse tuning.** Find the real closed and open pulse widths on the car and set `DRS_PULSE_CLOSED_US` / `DRS_PULSE_OPEN_US`.
- **Buzzer type.** Confirm whether the buzzer is active (default: BTS channel fully on) or passive (`BUZZER_PASSIVE_PWM = 1`, set `BUZZER_PWM_FREQ_HZ`, and put the buzzer pin on a timer channel).
- **Current-sense scaling.** Fill in `BTS7008_KILIS`, `BTS7200_KILIS` (datasheets) and `BTS_IS_RESISTOR_OHMS` (schematic) to get load current in mA; until then only the IS voltage is reported.
- **Hardware test.** The port has been compiled and its logic unit-tested on a PC, but not run on a board yet.

## Building

See [`stm32-port/README.md`](stm32-port/README.md): `./tools/fetch_hal.sh`, then `make` and `make test` in `stm32-port/`.
