# fsae-pdu-firmware

Firmware for the power distribution unit (PDU) of the CBU Lancers Electric Racing Formula SAE EV. The PDU receives commands from the ECU over CAN, switches the low-voltage loads (brake light, ready-to-drive buzzer, cooling pump and fans, DRS servo), and reports LV battery voltage and the BSPD fault back to the ECU.

| Folder | Contents |
|---|---|
| [`original-arduino/`](original-arduino/) | The original Arduino PDU code, kept verbatim for reference |
| [`stm32-port/`](stm32-port/) | The port to the new STM32G0B1RET6 PDU board (C, STM32CubeG0 HAL) |

## Credits

The original PDU firmware was written by **Jacob Santos** and **Christian Kuklis** (CBU Lancers Electric Racing, California Baptist University). The copy in `original-arduino/` is the current car's code from `cbu-sae-ev/c6-computer-system` (`firmware/pdu`). Those files match the earlier C5 PDU in `cbu-sae-ev/c5-computer-system` (`C5 Development Code/PDU`) except `BUZZ_TIME` in `buzzer.h`: 2000 ms in C6, 100 ms (a bench value) in C5. The STM32 port keeps their CAN protocol and behavior, with the changes listed below.

## CAN protocol

Classic CAN, 500 kbps, 11-bit identifiers. This is byte-for-byte the same protocol as the Arduino PDU, so the new board drops into the car without ECU changes.

| ID | Name | Direction | Rate | Byte | Meaning |
|---|---|---|---|---|---|
| `0x541` | PDU_CONTROL | ECU to PDU | 20 Hz (every 50 ms, in all ECU states) | 0, bit 0 | Brake light |
| | | | | 0, bit 1 | Buzzer: on while set (the ECU sets it at ready-to-drive and clears it after 2 s) |
| | | | | 0, bit 2 | Cooling: water pump, radiator fan, battery fan |
| | | | | 0, bit 3 | DRS open |
| | | | | 1-7 | Unused |
| `0x540` | PDU_DATA | PDU to ECU | 10 Hz | 0-1 | LV battery voltage x 100, little-endian (1234 = 12.34 V) |
| | | | | 2 | LV fault (0 = OK, 1 = low voltage) |
| | | | | 3 | BSPD fault (0 = OK, 1 = fault); the ECU goes straight to its ERROR state |
| | | | | 4 | Always 0 (the ECU labels it "DRS angle" but does not read it) |
| | | | | 5-7 | Always 0 (reserved in the ECU, not read) |

The ECU side was checked against the team's C6 ECU code (`firmware/ecu`): `StateMachine::_sendCANBus()` calls `SendPDUControl()` every 50 ms (`TIMER_CAN_SEND_MS = 50`) from the post-functions of every state, including ERROR. On ready-to-drive it sets bit 1 and clears it itself after 2000 ms, so the ECU times the ready-to-drive sound. It labels PDU_DATA byte 4 "DRS angle" and bytes 5-7 reserved, but reads none of them, so the PDU keeps bytes 4-7 at 0 to stay byte-identical to the Arduino frame. Bytes 4-7 could later carry the BTS current-sense readings, but that needs a matching ECU change.

## Original to new mapping

| Original Arduino | STM32 port |
|---|---|
| `pdu.ino` `setup()` / `loop()` | `Core/Src/main.c` (clock and peripheral init) and `Core/Src/pdu_app.c` (main loop) |
| `pins.h` (Arduino Mega pin numbers) | `Core/Inc/board_pins.h` (all pins in one file; PC10 `VBUS_SENSE` was added per the schematic dated 2027-01-01) and the CubeMX settings in `CUBEMX.md` |
| `canbus.h`: MCP2515 over SPI (`CAN_CS`, `CAN_INT`) | `Core/Src/pdu_can.c`: internal FDCAN1 in classic mode with a TCAN1044 transceiver, hardware filter for 0x541 only |
| `brake.h`: `BRAKE_LIGHT_PWM` | U8 BTS7200-2EPA IN0, `pdu_logic.c` |
| `buzzer.h`: `BUZZER_PWM`, `analogWrite(76)` | U8 BTS7200-2EPA IN1. On/off is `pdu_logic_step`; `pdu_app.c` drives the pin (fully on, or a passive-PWM square wave that starts and stops with the output) |
| `fan.h`: `COOLING_RELAY` | U7 BTS7008-2EPA: IN0 water pump, IN1 radiator fan, `pdu_logic.c` (`step_cooling`) |
| `fan.h`: `BATTERY_FAN_RELAY` | U9 BTS7008-2EPA IN0 battery fan (U9 IN1 is a spare, held off) |
| `drs.h`: Arduino `Servo` on `DRS_PWM` | TIM3 channel 1, 50 Hz PWM set in microseconds, `pdu_drs_pulse_us()` |
| `lvsensor.h`: `analogRead(A0)`, 10-bit, `raw / 1023 * 15` | `pdu_sense.c` (ADC1, 12-bit) and `pdu_logic.c` (`raw / 4095 * 3.3 * 6`, hysteresis) |
| `bspd.h`: `digitalRead(BSPD_FAULT_PIN)` | `pdu_app.c` (`read_bspd_pin_high`), raw pin, active high and fail-safe (100k pull-up on the board); debounced in `pdu_logic.c` (`pdu_logic_set_bspd`); options in `pdu_config.h` |
| `Serial` prints, `printFrame()` every loop | `debug_uart.c`: optional, non-blocking, status lines twice a second on the ST-Link VCP. `harness_uart.c` mirrors them on the main harness connector (J1) |
| (none) | `pdu_sense.c`: BTS IS current-sense pins and total LV current (INA186A4, PC5 / ADC1_IN18) read on the ADC (not sent on CAN) |
| (none) | Status LED heartbeat (PB3); PGOOD (PC1) and BRAKE_PRESSED (PC8) open-drain inputs with 10k pull-ups, shown in the debug output (not sent on CAN). PC8 stays an input and is never driven as an output |
| (none) | `vbus_detect.c`: USB VBUS sense (PC10 net `VBUS_SENSE`, R66/R67 divider, C48), debounced, shown as `vbus=` in the debug output (not sent on CAN). `usb_gate.c`: keeps USB disconnected; there is no USB stack |

## Behavior changes

1. **No blocking on serial.** The original waited in `setup()` until a USB serial port was opened (`while (!Serial) {}`) and printed on every loop. Debug output is now optional (`DEBUG_UART_ENABLE`) and never blocks; text is dropped if the buffer is full. The same lines are mirrored on a transmit-only harness console (`HARNESS_UART_ENABLE`) with its own buffer and the same drop rule. See [Reading the harness console](stm32-port/README.md#reading-the-harness-console).
2. **LV voltage.** 100k/20k divider (x6) into a 12-bit ADC at 3.3 V: V = raw / 4095 x 3.3 x 6 (19.8 V full scale), sampled with the longest ADC sample time (160.5 cycles) and averaged over 8 readings. The fault now has hysteresis: it sets below 11.5 V and clears above 11.8 V (the original used one 11.5 V threshold). The value sent on CAN is rounded rather than truncated.
3. **BSPD fault (fail-safe).** Still an active-high GPIO input (pin high = fault, PDU_DATA byte 3 = 1) with no internal pull. The BSPD FAULT output is open drain (2N7002 with a 10k pull-up to the BSPD's 5 V): low when good, high on a fault. On the PDU it goes through a 10k series resistor and a BAT54S clamp to 3.3 V. A **100k pull-up to 3.3 V is fitted on every PDU board** (bench and car) on the MCU side of the series resistor and clamp, and there is never a pull-down, so a disconnected BSPD cable reads high, i.e. as a fault: the ECU goes to ERROR and the car will not drive. An optional 10 nF from the pin to GND is recommended fitted. The clamp lets the pin sit near 3.5 V on a fault, so the BSPD input must be on a **5 V-tolerant (FT) pin**. PC0 is FT_a on the STM32G0B1 (LQFP64 pin 13), so it meets that rule.
   - **Debounce:** the pin is read on every main-loop pass (the loop never blocks, so many samples per 1 ms tick). Byte 3 is set only after the pin has read high continuously for `BSPD_DEBOUNCE_MS` (default 20 ms, allowed 1-50 ms; the 1 ms tick makes it 19-20 ms in practice). Any low reading restarts the timer and clears byte 3 at once. At boot the fault is clear until the pin has been high for the debounce time. The original Arduino code reported every raw reading.
   - **Bench testing without a BSPD:** jumper the BSPD fault pin to GND, ideally with a dummy mating plug whose signal is shorted to GND. That reads healthy (byte 3 = 0). Removing it tests the fault path (byte 3 = 1 after the debounce, ECU goes to ERROR). The jumper or dummy plug **must be removed before the board goes in the car**, or a real BSPD fault would never be seen.
   - The MCU's internal pull is always NONE. There is no internal pull-up option: in parallel with the fitted 100k, the internal pull-up would put a healthy low at about 1.10 V worst case (25 kΩ minimum), above VIL max (0.99 V at 3.3 V), so a good BSPD could read as a fault. With only the 100k, a healthy low is 0.30 V. Defining `BSPD_INTERNAL_PULLUP` is a build error. Never fit or select a pull-down: against the 100k pull-up it would make an unplugged input read low, which is healthy. The build rejects any `BSPD_INPUT_PULL` override and an active-low setting for that reason.
4. **Brake light.** Bit 0 switches the U8 brake channel on and off, as before. A hardware brake-pressure comparator on the board can also turn the brake light on, independent of the MCU.
5. **Cooling and CAN timeout.** Bit 2 turns on three outputs, staggered about 100 ms apart to spread the inrush current: water pump, then radiator fan, then battery fan. They turn off together. **Fail-safe:** if no 0x541 frame arrives for 500 ms (`PDU_CONTROL_TIMEOUT_MS`, including right after power-up), cooling is forced on, DRS is forced to the closed pulse, and the buzzer is forced off. The brake light keeps its last command, because a hardware comparator can also turn it on. The next 0x541 resumes normal control. The timeout assumes 0x541 at 20 Hz, which was verified against the team's C6 ECU (`SendPDUControl()` every 50 ms via `TIMER_CAN_SEND_MS`, in all states including ERROR), so 500 ms is about 10 missed frames.
6. **Buzzer.** The buzzer follows bit 1 directly: on while the bit is set, off when it is clear. The ECU times the 2 s ready-to-drive sound (EV.9.7.2 requires 1 to 3 s) by clearing the bit itself after 2000 ms, so the PDU has no 2 s timer of its own. The original Arduino code also ran a 2 s one-shot on the PDU (`BUZZ_TIME`); that duplicate was removed. A CAN timeout forces the buzzer off; the next 0x541 is followed again. The BTS channel is driven fully on instead of the original `analogWrite(76)` (about 30 % PWM). If the buzzer turns out to be a passive one, set `BUZZER_PASSIVE_PWM = 1` to drive a square wave at `BUZZER_PWM_FREQ_HZ` instead. That wave starts when the output turns on and stops when it turns off; the pin is held low at boot, while the bit is clear, and on a CAN timeout.
7. **DRS.** Bit 3 selects open or closed. A 50 Hz timer PWM is set directly in microseconds: 1000 us closed and 1300 us open by default (`DRS_PULSE_CLOSED_US`, `DRS_PULSE_OPEN_US`), clamped to 500-2500 us. **These need tuning on the car.** A CAN timeout forces the closed pulse. The original DRS code was never finished (it had a FIXME): it mapped "30 %" to 54 degrees and, through the Arduino `Servo` library's 544-2400 us range, actually produced about 544 us closed and 1100 us open.
8. **Overflow-safe timing.** Every interval check is `now - last >= interval` on the 32-bit millisecond tick, which stays correct when the counter wraps after about 49.7 days. The original `millis() >= last + interval` checks break at the wrap, and its CAN send could burst to catch up after a stall.
9. **CAN robustness.** Only classic 0x541 data frames are accepted (hardware filter, 11-bit ID). Bytes past a short frame's length read as 0. A full TX FIFO retries on the next loop instead of blocking or skipping the period. While the controller is bus-off, queued frames are cancelled and new ones are not accepted until it has recovered; clearing `CCCR.INIT` starts the standard 129 x 11 recessive-bit recovery. FDCAN is classic mode at 500 kbit/s from the 64 MHz kernel clock (8 MHz HSE, PCLK1, divider 1): prescaler 4, 32 time quanta, sample point 87.5 %.
10. **Current sense.** Each IS pin has 1.2 kΩ to GND. `I_mA = V_mV * kILIS / 1200`. The per-channel calibration factors default to the datasheet typicals: U7 and U9 (BTS7008-2EPA) 5450 (~0.22 V/A, ~15 A at 3.3 V), U8 (BTS7200-2EPA) 670 (~1.79 V/A, ~1.8 A at 3.3 V). `V_IS` above 3.1 V is a channel fault (short, overcurrent, or overtemperature; a BAT54S clamps the pin), not a current. DEN is driven high and DSEL starts on channel 0; after either pin changes, sampling waits 100 µs (`BTS_IS_SETTLE_US`, a placeholder). Readings are in the debug output only. Bytes 4-7 of PDU_DATA stay 0. **Total current:** an INA186A4 (gain 200) on a 0.5 mΩ shunt gives 100 mV/A on PC5 (ADC1_IN18), the fifth ADC conversion: `I(A) = raw * 33 / 4095` (~33 A full scale), minus `I_TOTAL_ZERO_OFFSET_MV` (default 0; calibrate the few mV of amplifier offset on the bench). It is printed in the debug output next to the BTS currents and is not sent on CAN. ADC1 now uses the fixed (channel-order) sequencer, because IN18 does not fit the fully configurable one.
11. **Watchdog.** A 1 s independent watchdog (LSI, not the HSE) is refreshed every main-loop pass and frozen while the debugger is halted. A hung loop resets the MCU. Until the first ADC conversion, PDU_DATA reports an LV fault so a dead ADC cannot look like 0 V and healthy. Load outputs are off at boot; cooling turns on only after the 500 ms fail-safe.

## Open TODOs

- **Harness console bench check.** The read-only console on USART1 (PB6 = TX on J1 pin 1, PB7 = RX on J1 pin 16, GND on J1 pin 10 or any of pins 18-22) has not been run on a board. Check the J1 pinout, the output, and that plugging, unplugging or driving the cable has no effect on the PDU.
- **VBUS sense bench check.** PC10 (`VBUS_SENSE`) has not been tried on a board. Plug and unplug USB and check that `vbus=` in the debug output follows, and that no USB device appears on the PC.
- **I_TOTAL offset.** Measure the INA186A4 zero-current output on each board and set `I_TOTAL_ZERO_OFFSET_MV`.
- **DRS pulse tuning.** Find the real closed and open pulse widths on the car and set `DRS_PULSE_CLOSED_US` / `DRS_PULSE_OPEN_US`.
- **Buzzer type.** Confirm whether the buzzer is active (default: BTS channel fully on) or passive (`BUZZER_PASSIVE_PWM = 1`, set `BUZZER_PWM_FREQ_HZ`, and put the buzzer pin on a timer channel).
- **Current-sense calibration.** `BTS_U7_CH0_KILIS` through `BTS_U9_CH1_KILIS` default to the datasheet typicals (5450 on the BTS7008 channels, 670 on the BTS7200 channels) with `BTS_IS_RSENSE_OHMS` = 1200. Trim a channel if its measured gain differs. `BTS_IS_SETTLE_US` is 100 µs until it is measured on the board. On the BTS7200, 3.1 V is about 1.73 A, close to the ~1.8 A full-scale figure, so confirm a real brake-light current does not sit above `BTS_IS_FAULT_MV` or the debug fault flag will assert. That flag is not on CAN.
- **Hardware test.** The port has been compiled and its logic unit-tested on a PC, but not run on a board yet.

## Building

See [`stm32-port/README.md`](stm32-port/README.md): `./tools/fetch_hal.sh`, then `make` and `make test` in `stm32-port/`.
