# Original Arduino PDU code

This folder holds the original CBU Lancers Electric Racing PDU code by Jacob Santos and Christian Kuklis, copied unchanged from the team's private repo `cbu-sae-ev/c6-computer-system` (`firmware/pdu`), the current car's code. The C6 files are the same as the earlier C5 code in `cbu-sae-ev/c5-computer-system` (`C5 Development Code/PDU`) except for `BUZZ_TIME` in `buzzer.h`: 2000 ms in C6, 100 ms (a bench value) in C5.

The files in `pdu/` are kept exactly as written, including these typos from the original. Please don't "fix" them in this folder:

- `canbus.h`, line 1: `include <mcp2515_can.h>` (missing `#`)
- `drs.h`, line 1: `include <Servo.h>` (missing `#`)
- `bspd.h`, line 1: `/check for BSPD Fault` (one slash instead of `//`)

Any changes for the new STM32G0 board belong in `../stm32-port/`.
