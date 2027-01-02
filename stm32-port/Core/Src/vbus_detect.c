/*
 * vbus_detect.c - debounced USB VBUS presence. See vbus_detect.h.
 */
#include "vbus_detect.h"

#include "pdu_config.h"

void vbus_detect_init(vbus_detect_t *v)
{
    v->pin_high = false;
    v->high_since_ms = 0u;
    v->vbus_present = false;
}

void vbus_detect_update(vbus_detect_t *v, bool pin_high, uint32_t now_ms)
{
    if (!pin_high) {
        v->pin_high = false;
        v->vbus_present = false;
        return;
    }
    if (!v->pin_high) {
        v->pin_high = true;
        v->high_since_ms = now_ms;
    }
    if ((uint32_t)(now_ms - v->high_since_ms) >= VBUS_DEBOUNCE_MS) {
        v->vbus_present = true;
    }
}
