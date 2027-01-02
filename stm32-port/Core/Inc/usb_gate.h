/*
 * usb_gate.h - the only place allowed to connect the PDU to a USB host.
 *
 * "Connect" means setting USB_BCDR.DPPU, the internal D+ pull-up. A device
 * must not pull D+ up while VBUS is absent, so DPPU follows the debounced
 * VBUS state (vbus_detect.h).
 *
 * There is no USB stack in this firmware. With USB_DEVICE_ENABLE = 0 (the
 * default, pdu_config.h) no code that sets DPPU is compiled, and the USB
 * peripheral is held in reset with its clock off, so USB never connects.
 *
 * RULES FOR A FUTURE USB STACK. It must go through this gate:
 *   - Build with USB_DEVICE_ENABLE = 1. The stack owns the USB clock, the
 *     48 MHz source, PWR_CR2.USV, the interrupt and the endpoints; the gate
 *     owns DPPU only.
 *   - Never set DPPU anywhere else. HAL_PCD_Start(), HAL_PCD_DevConnect(),
 *     USB_DevConnect() and TinyUSB's dcd_connect() all set it directly, so
 *     leave those calls out or route them here.
 *   - Finish initializing the stack before pdu_app_run() first runs: once
 *     the USB clock is on, the gate connects as soon as VBUS is present.
 */
#ifndef USB_GATE_H
#define USB_GATE_H

#include <stdbool.h>

/* Put USB in its disconnected state. Call once at start-up. */
void usb_gate_init(void);

/* Set DPPU while vbus_present, clear it otherwise. Call every main-loop
 * pass. Does nothing with USB_DEVICE_ENABLE = 0, while the USB peripheral
 * clock is off, or while USB is held in reset. */
void usb_connect_update(bool vbus_present);

#endif /* USB_GATE_H */
