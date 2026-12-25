/*
 * pdu_logic.c - hardware-independent PDU behavior. See pdu_logic.h.
 */
#include "pdu_logic.h"

#include <string.h>

#include "pdu_config.h"

void pdu_logic_init(pdu_logic_t *s, uint32_t now_ms)
{
    memset(s, 0, sizeof(*s));
    /* Outputs start off, buzzer included. The control timeout starts now,
     * so cooling comes on 500 ms after power-up if the ECU is silent. */
    s->last_control_ms = now_ms;
}

void pdu_logic_on_control(pdu_logic_t *s, const uint8_t *data, uint8_t len,
                          uint32_t now_ms)
{
    if (len > sizeof(s->control)) {
        len = sizeof(s->control);
    }
    memset(s->control, 0, sizeof(s->control));
    memcpy(s->control, data, len);
    s->last_control_ms = now_ms;
}

uint16_t pdu_lv_raw_to_cv(uint16_t raw)
{
    if (raw > ADC_FULL_SCALE) {
        raw = ADC_FULL_SCALE;
    }
    /* raw * 3300 mV * 6 / 4095 gives mV; /10 more gives centivolts. */
    const uint32_t num = (uint32_t)raw * ADC_VREF_MV * LV_DIVIDER_RATIO;
    const uint32_t den = (uint32_t)ADC_FULL_SCALE * 10u;
    return (uint16_t)((num + den / 2u) / den);
}

void pdu_logic_set_lv_raw(pdu_logic_t *s, uint16_t raw)
{
    s->lv_cv = pdu_lv_raw_to_cv(raw);
    s->lv_valid = true;

    if (!s->lv_fault && s->lv_cv < LV_FAULT_SET_CV) {
        s->lv_fault = true;
    } else if (s->lv_fault && s->lv_cv > LV_FAULT_CLEAR_CV) {
        s->lv_fault = false;
    }
}

void pdu_logic_set_bspd(pdu_logic_t *s, bool pin_high, uint32_t now_ms)
{
    if (!pin_high) {
        s->bspd_pin_high = false;
        s->bspd_fault = false;
        return;
    }
    if (!s->bspd_pin_high) {
        s->bspd_pin_high = true;
        s->bspd_high_since_ms = now_ms;
    }
    if ((uint32_t)(now_ms - s->bspd_high_since_ms) >= BSPD_DEBOUNCE_MS) {
        s->bspd_fault = true;
    }
}

bool pdu_logic_control_timed_out(const pdu_logic_t *s, uint32_t now_ms)
{
    return (uint32_t)(now_ms - s->last_control_ms) >= PDU_CONTROL_TIMEOUT_MS;
}

uint16_t pdu_drs_pulse_us(bool open)
{
    uint32_t us = open ? DRS_PULSE_OPEN_US : DRS_PULSE_CLOSED_US;
    if (us < DRS_PULSE_MIN_US) {
        us = DRS_PULSE_MIN_US;
    }
    if (us > DRS_PULSE_MAX_US) {
        us = DRS_PULSE_MAX_US;
    }
    return (uint16_t)us;
}

static void step_cooling(pdu_logic_t *s, uint32_t now_ms)
{
    const bool requested = (s->control[0] & CTRL_BIT_COOLING) != 0u ||
                           pdu_logic_control_timed_out(s, now_ms);

    if (!requested) {
        s->cooling_stage = 0u;
    } else if (s->cooling_stage == 0u) {
        s->cooling_stage = 1u;
        s->cooling_stage_ms = now_ms;
    } else if (s->cooling_stage < 3u &&
               (uint32_t)(now_ms - s->cooling_stage_ms) >= COOLING_STAGGER_MS) {
        s->cooling_stage++;
        s->cooling_stage_ms = now_ms;
    }

    s->out.pump    = s->cooling_stage >= 1u;
    s->out.rad_fan = s->cooling_stage >= 2u;
    s->out.bat_fan = s->cooling_stage >= 3u;
}

void pdu_logic_step(pdu_logic_t *s, uint32_t now_ms)
{
    const bool timed_out = pdu_logic_control_timed_out(s, now_ms);

    /* The brake light can also be switched on by the hardware brake-pressure
     * comparator, independent of this bit and of the MCU. A CAN timeout
     * leaves the last command alone. */
    s->out.brake_light = (s->control[0] & CTRL_BIT_BRAKE_LIGHT) != 0u;
    /* Timeout closes the flap (closed PWM). The next 0x541 follows the bit. */
    s->out.drs_open = !timed_out && (s->control[0] & CTRL_BIT_DRS) != 0u;
    /* The ECU times the ready-to-drive sound (it clears the bit after 2 s),
     * so the buzzer just follows the bit. Timeout forces it off. */
    s->out.buzzer = !timed_out && (s->control[0] & CTRL_BIT_BUZZER) != 0u;
    step_cooling(s, now_ms);
}

pdu_bts_is_t pdu_bts_from_mv(uint16_t is_mv, uint32_t kilis)
{
    pdu_bts_is_t reading;

    if (is_mv > BTS_IS_FAULT_MV) {
        reading.fault = true;
        reading.load_ma = 0u;
        return reading;
    }
    reading.fault = false;
    /* I_mA = V_mV * kILIS / R, rounded to nearest. */
    reading.load_ma = (uint32_t)(((uint64_t)is_mv * kilis + (BTS_IS_RSENSE_OHMS / 2u)) /
                                 BTS_IS_RSENSE_OHMS);
    return reading;
}

uint32_t pdu_itotal_raw_to_ma(uint16_t raw, int32_t zero_offset_mv)
{
    if (raw > ADC_FULL_SCALE) {
        raw = ADC_FULL_SCALE;
    }
    /* raw * 33000 mA / 4095, rounded to nearest. */
    const int32_t ma = (int32_t)(((uint32_t)raw * I_TOTAL_FULL_SCALE_MA + ADC_FULL_SCALE / 2u) /
                                 ADC_FULL_SCALE);
    const int32_t offset_ma = zero_offset_mv * 1000 / (int32_t)I_TOTAL_MV_PER_A;
    const int32_t net = ma - offset_ma;
    return (net > 0) ? (uint32_t)net : 0u;
}

void pdu_logic_pack_data(const pdu_logic_t *s, uint8_t out[8])
{
    out[0] = (uint8_t)(s->lv_cv & 0xFFu);
    out[1] = (uint8_t)((s->lv_cv >> 8) & 0xFFu);
    /* No conversion yet: report a fault. A dead ADC must not look like 0 V
     * and healthy. The first sample lands well before the first 10 Hz frame. */
    out[2] = (!s->lv_valid || s->lv_fault) ? 0x01u : 0x00u;
    out[3] = s->bspd_fault ? 0x01u : 0x00u;
    /* BTS current and IS faults stay off the bus. Bytes 4-7 are zero so
     * PDU_DATA stays byte-identical to the original Arduino frame. */
    out[4] = 0x00u;
    out[5] = 0x00u;
    out[6] = 0x00u;
    out[7] = 0x00u;
}
