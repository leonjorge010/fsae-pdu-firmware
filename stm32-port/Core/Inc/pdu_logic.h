/*
 * pdu_logic.h - hardware-independent PDU behavior.
 *
 * Everything here is plain C with no HAL calls, so it can be unit-tested on
 * a PC (see tests/). All times are HAL_GetTick() milliseconds and every
 * interval check is written as (now - last >= interval), which stays
 * correct when the 32-bit tick counter wraps.
 */
#ifndef PDU_LOGIC_H
#define PDU_LOGIC_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    bool pump;          /* U7 IN0 */
    bool rad_fan;       /* U7 IN1 */
    bool brake_light;   /* U8 IN0 */
    bool buzzer;        /* U8 IN1 */
    bool bat_fan;       /* U9 IN0 */
    bool drs_open;      /* DRS servo: open / closed pulse */
} pdu_outputs_t;

typedef struct {
    uint8_t  control[8];        /* last PDU_CONTROL payload */
    uint32_t last_control_ms;   /* time of the last PDU_CONTROL frame */

    uint8_t  cooling_stage;     /* 0 = off, 1 = pump, 2 = +radiator, 3 = +battery fan */
    uint32_t cooling_stage_ms;

    bool     lv_valid;
    uint16_t lv_cv;             /* LV voltage in centivolts */
    bool     lv_fault;
    bool     bspd_pin_high;         /* last raw BSPD pin reading */
    uint32_t bspd_high_since_ms;    /* start of the current high run */
    bool     bspd_fault;            /* debounced; this is what goes on CAN */

    pdu_outputs_t out;
} pdu_logic_t;

void pdu_logic_init(pdu_logic_t *s, uint32_t now_ms);

/* Store a received PDU_CONTROL (0x541) payload. Bytes past len read as 0. */
void pdu_logic_on_control(pdu_logic_t *s, const uint8_t *data, uint8_t len,
                          uint32_t now_ms);

/* Feed an averaged 12-bit ADC reading of the LV divider. */
void pdu_logic_set_lv_raw(pdu_logic_t *s, uint16_t raw);

/* Feed one raw BSPD pin sample (true = high = fault level). The fault is
 * reported only after the pin has read high continuously for
 * BSPD_DEBOUNCE_MS. Any low sample restarts the timer and clears the fault
 * at once. Call every main-loop pass. */
void pdu_logic_set_bspd(pdu_logic_t *s, bool pin_high, uint32_t now_ms);

/* Recompute s->out from the latest inputs. Call every main-loop pass.
 * If no 0x541 has arrived for PDU_CONTROL_TIMEOUT_MS, cooling is forced
 * on, DRS is forced closed, and the buzzer output is forced off. The
 * brake light is left on its last command. */
void pdu_logic_step(pdu_logic_t *s, uint32_t now_ms);

bool pdu_logic_control_timed_out(const pdu_logic_t *s, uint32_t now_ms);

/* Build the PDU_DATA (0x540) payload. */
void pdu_logic_pack_data(const pdu_logic_t *s, uint8_t out[8]);

/* raw / 4095 * 3.3 V * 6, in centivolts, rounded to nearest. */
uint16_t pdu_lv_raw_to_cv(uint16_t raw);

/* Servo pulse width in us for the DRS state, clamped to the safe range. */
uint16_t pdu_drs_pulse_us(bool open);

/* One BTS IS reading. fault means V_IS is above BTS_IS_FAULT_MV, in which
 * case load_ma is 0 and must not be treated as a current. Not sent on CAN. */
typedef struct {
    bool fault;
    uint32_t load_ma;
} pdu_bts_is_t;

pdu_bts_is_t pdu_bts_from_mv(uint16_t is_mv, uint32_t kilis);

/* Total LV current in mA from a raw 12-bit I_TOTAL reading:
 * raw * 33 A / 4095, minus zero_offset_mv (10 mA per mV at 100 mV/A),
 * clamped at 0. Pass I_TOTAL_ZERO_OFFSET_MV. Not sent on CAN. */
uint32_t pdu_itotal_raw_to_ma(uint16_t raw, int32_t zero_offset_mv);

#endif /* PDU_LOGIC_H */
