/*
 * vbus_detect.h - debounced USB VBUS presence (PC10 VBUS_SENSE, see board_pins.h).
 *
 * Plain C with no HAL calls, so it is unit-tested on a PC. Same scheme as
 * the BSPD debounce in pdu_logic.c: VBUS counts as present only after the
 * pin has read high continuously for VBUS_DEBOUNCE_MS, and any low sample
 * restarts the timer and clears it at once. Times are HAL_GetTick()
 * milliseconds and stay correct when the 32-bit counter wraps.
 */
#ifndef VBUS_DETECT_H
#define VBUS_DETECT_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    bool     pin_high;          /* last raw pin reading */
    uint32_t high_since_ms;     /* start of the current high run */
    bool     vbus_present;      /* debounced */
} vbus_detect_t;

/* VBUS starts as not present. */
void vbus_detect_init(vbus_detect_t *v);

/* Feed one raw pin sample. Call every main-loop pass. */
void vbus_detect_update(vbus_detect_t *v, bool pin_high, uint32_t now_ms);

#endif /* VBUS_DETECT_H */
