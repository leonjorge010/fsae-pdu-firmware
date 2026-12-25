/*
 * Host unit tests for pdu_logic.c. Run with `make test` (needs a native gcc).
 */
#include <stdio.h>
#include <string.h>

#include "pdu_config.h"
#include "pdu_logic.h"

static int failures;

#define CHECK(cond)                                                     \
    do {                                                                \
        if (!(cond)) {                                                  \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);      \
            failures++;                                                 \
        }                                                               \
    } while (0)

static void control(pdu_logic_t *s, uint8_t byte0, uint32_t now)
{
    const uint8_t frame[8] = {byte0, 0, 0, 0, 0, 0, 0, 0};
    pdu_logic_on_control(s, frame, 8, now);
}

/* Raw ADC count that gives the requested centivolts (rounded up). */
static uint16_t raw_for_cv(uint32_t cv)
{
    for (uint32_t raw = 0; raw <= ADC_FULL_SCALE; raw++) {
        if (pdu_lv_raw_to_cv((uint16_t)raw) >= cv) {
            return (uint16_t)raw;
        }
    }
    return ADC_FULL_SCALE;
}

static void test_lv_conversion(void)
{
    CHECK(pdu_lv_raw_to_cv(0) == 0);
    CHECK(pdu_lv_raw_to_cv(4095) == 1980);          /* 3.3 V * 6 = 19.80 V */
    CHECK(pdu_lv_raw_to_cv(2048) == 990);           /* mid-scale ~ 9.90 V */
    CHECK(pdu_lv_raw_to_cv(2482) == 1200);          /* 2482/4095*19.8 = 12.0006 V */
    CHECK(pdu_lv_raw_to_cv(5000) == 1980);          /* clamped */
}

static void test_lv_hysteresis(void)
{
    pdu_logic_t s;
    pdu_logic_init(&s, 0);

    pdu_logic_set_lv_raw(&s, raw_for_cv(1200));
    CHECK(!s.lv_fault);
    pdu_logic_set_lv_raw(&s, raw_for_cv(1150));
    CHECK(!s.lv_fault);                             /* 11.50 V is not below 11.5 */
    pdu_logic_set_lv_raw(&s, raw_for_cv(1149));
    CHECK(s.lv_fault);                              /* below 11.5 V: set */
    pdu_logic_set_lv_raw(&s, raw_for_cv(1170));
    CHECK(s.lv_fault);                              /* in the band: hold */
    pdu_logic_set_lv_raw(&s, raw_for_cv(1180));
    CHECK(s.lv_cv == 1180 && s.lv_fault);           /* 11.80 V is not above 11.8 */
    pdu_logic_set_lv_raw(&s, raw_for_cv(1181));
    CHECK(!s.lv_fault);                             /* above 11.8 V: clear */
    pdu_logic_set_lv_raw(&s, raw_for_cv(1160));
    CHECK(!s.lv_fault);                             /* in the band: hold */
}

static void test_lv_invalid_is_fault(void)
{
    pdu_logic_t s;
    uint8_t out[8];

    pdu_logic_init(&s, 0);
    memset(out, 0xAA, sizeof(out));
    pdu_logic_pack_data(&s, out);
    CHECK(out[0] == 0 && out[1] == 0);
    CHECK(out[2] == 0x01);                          /* no sample yet: fault */
    CHECK(out[3] == 0);
    CHECK(out[4] == 0 && out[5] == 0 && out[6] == 0 && out[7] == 0);
}

static void test_data_frame(void)
{
    pdu_logic_t s;
    uint8_t out[8];

    pdu_logic_init(&s, 0);
    pdu_logic_set_lv_raw(&s, raw_for_cv(1105));     /* 11.05 V -> 1105 = 0x0451 */
    pdu_logic_set_bspd(&s, true, 0);
    pdu_logic_set_bspd(&s, true, BSPD_DEBOUNCE_MS);
    memset(out, 0xAA, sizeof(out));
    pdu_logic_pack_data(&s, out);

    CHECK(s.lv_cv == 1105);
    CHECK(out[0] == 0x51 && out[1] == 0x04);        /* little-endian */
    CHECK(out[2] == 0x01);                          /* LV fault */
    CHECK(out[3] == 0x01);                          /* BSPD fault */
    CHECK(out[4] == 0 && out[5] == 0 && out[6] == 0 && out[7] == 0);

    pdu_logic_set_bspd(&s, false, BSPD_DEBOUNCE_MS + 1u);
    pdu_logic_set_lv_raw(&s, raw_for_cv(1300));
    pdu_logic_pack_data(&s, out);
    CHECK(out[0] == 0x14 && out[1] == 0x05);        /* 1300 = 0x0514 */
    CHECK(out[2] == 0x00 && out[3] == 0x00);
}

static void test_brake_and_drs(void)
{
    pdu_logic_t s;
    pdu_logic_init(&s, 0);

    control(&s, CTRL_BIT_BRAKE_LIGHT, 10);
    pdu_logic_step(&s, 10);
    CHECK(s.out.brake_light && !s.out.drs_open);

    control(&s, CTRL_BIT_DRS, 20);
    pdu_logic_step(&s, 20);
    CHECK(!s.out.brake_light && s.out.drs_open);

    CHECK(pdu_drs_pulse_us(false) == 1000);
    CHECK(pdu_drs_pulse_us(true) == 1300);
}

static void test_short_frame(void)
{
    pdu_logic_t s;
    const uint8_t one[1] = {CTRL_BIT_BRAKE_LIGHT};

    pdu_logic_init(&s, 0);
    control(&s, 0xFF, 0);
    pdu_logic_on_control(&s, one, 1, 5);
    CHECK(s.control[0] == CTRL_BIT_BRAKE_LIGHT);
    CHECK(s.control[1] == 0 && s.control[7] == 0);
}

static void test_cooling_stagger(void)
{
    pdu_logic_t s;
    pdu_logic_init(&s, 0);

    control(&s, CTRL_BIT_COOLING, 1000);
    pdu_logic_step(&s, 1000);
    CHECK(s.out.pump && !s.out.rad_fan && !s.out.bat_fan);
    control(&s, CTRL_BIT_COOLING, 1099);
    pdu_logic_step(&s, 1099);
    CHECK(s.out.pump && !s.out.rad_fan && !s.out.bat_fan);
    control(&s, CTRL_BIT_COOLING, 1100);
    pdu_logic_step(&s, 1100);
    CHECK(s.out.pump && s.out.rad_fan && !s.out.bat_fan);
    control(&s, CTRL_BIT_COOLING, 1200);
    pdu_logic_step(&s, 1200);
    CHECK(s.out.pump && s.out.rad_fan && s.out.bat_fan);

    control(&s, 0, 1300);
    pdu_logic_step(&s, 1300);
    CHECK(!s.out.pump && !s.out.rad_fan && !s.out.bat_fan);
}

static void test_cooling_failsafe(uint32_t t0)
{
    pdu_logic_t s;
    pdu_logic_init(&s, t0);

    pdu_logic_step(&s, t0 + 499);
    CHECK(!s.out.pump);                             /* ECU silent, not yet timed out */
    pdu_logic_step(&s, t0 + 500);
    CHECK(s.out.pump && !s.out.rad_fan);            /* timeout: cooling on, staggered */
    pdu_logic_step(&s, t0 + 600);
    CHECK(s.out.rad_fan && !s.out.bat_fan);
    pdu_logic_step(&s, t0 + 700);
    CHECK(s.out.bat_fan);

    control(&s, 0, t0 + 800);                       /* ECU back, cooling not requested */
    pdu_logic_step(&s, t0 + 800);
    CHECK(!s.out.pump && !s.out.rad_fan && !s.out.bat_fan);

    pdu_logic_step(&s, t0 + 1299);
    CHECK(!s.out.pump);
    pdu_logic_step(&s, t0 + 1300);                  /* silent again for 500 ms */
    CHECK(s.out.pump);
}

static void test_buzzer_follows_bit(void)
{
    pdu_logic_t s;
    pdu_logic_init(&s, 0);

    CHECK(!s.out.buzzer);                           /* off at boot, before any step */
    pdu_logic_step(&s, 0);
    CHECK(!s.out.buzzer);
    control(&s, CTRL_BIT_COOLING | CTRL_BIT_DRS | CTRL_BIT_BRAKE_LIGHT, 10);
    pdu_logic_step(&s, 10);
    CHECK(!s.out.buzzer);                           /* only bit 1 sounds the buzzer */
    CHECK(s.out.brake_light && s.out.drs_open && s.out.pump);
    control(&s, CTRL_BIT_BUZZER, 1000);
    pdu_logic_step(&s, 1000);
    CHECK(s.out.buzzer);                            /* on as soon as the bit is set */
    control(&s, CTRL_BIT_BUZZER, 3950);
    pdu_logic_step(&s, 3950);
    CHECK(s.out.buzzer);                            /* no PDU-side time limit */
    control(&s, 0, 4000);
    pdu_logic_step(&s, 4000);
    CHECK(!s.out.buzzer);                           /* off as soon as the bit clears */
    control(&s, CTRL_BIT_BUZZER, 4050);
    pdu_logic_step(&s, 4050);
    CHECK(s.out.buzzer);                            /* set again: on again */
    control(&s, CTRL_BIT_BUZZER | CTRL_BIT_BRAKE_LIGHT, 4100);
    pdu_logic_step(&s, 4100);
    CHECK(s.out.buzzer && s.out.brake_light);       /* other bits do not matter */
    control(&s, CTRL_BIT_BRAKE_LIGHT, 4150);
    pdu_logic_step(&s, 4150);
    CHECK(!s.out.buzzer && s.out.brake_light);
}

static void test_buzzer_timeout_forces_off(uint32_t t0)
{
    pdu_logic_t s;

    pdu_logic_init(&s, t0);
    CHECK(!s.out.buzzer);                           /* off at boot */
    control(&s, CTRL_BIT_BUZZER, t0);
    pdu_logic_step(&s, t0);
    CHECK(s.out.buzzer);
    pdu_logic_step(&s, t0 + PDU_CONTROL_TIMEOUT_MS - 1u);
    CHECK(s.out.buzzer);                            /* last frame still valid */
    pdu_logic_step(&s, t0 + PDU_CONTROL_TIMEOUT_MS);
    CHECK(!s.out.buzzer);                           /* timeout: forced off */
    CHECK((s.control[0] & CTRL_BIT_BUZZER) != 0u);  /* stored bit is still set */
    pdu_logic_step(&s, t0 + 5000u);
    CHECK(!s.out.buzzer);                           /* stays off while silent */

    /* CAN returns with the bit set: follow it again. A later timeout forces
     * it off while that bit stays set, and the next frame resumes. */
    control(&s, CTRL_BIT_BUZZER, t0 + 5010u);
    pdu_logic_step(&s, t0 + 5010u);
    CHECK(s.out.buzzer);
    pdu_logic_step(&s, t0 + 5010u + PDU_CONTROL_TIMEOUT_MS);
    CHECK((s.control[0] & CTRL_BIT_BUZZER) != 0u);
    CHECK(!s.out.buzzer);
    control(&s, CTRL_BIT_BUZZER, t0 + 5010u + PDU_CONTROL_TIMEOUT_MS + 10u);
    pdu_logic_step(&s, t0 + 5010u + PDU_CONTROL_TIMEOUT_MS + 10u);
    CHECK(s.out.buzzer);
    control(&s, 0, t0 + 5010u + PDU_CONTROL_TIMEOUT_MS + 20u);
    pdu_logic_step(&s, t0 + 5010u + PDU_CONTROL_TIMEOUT_MS + 20u);
    CHECK(!s.out.buzzer);

    /* A frame that lands exactly on the deadline is still in time. */
    pdu_logic_init(&s, t0);
    control(&s, CTRL_BIT_BUZZER, t0);
    pdu_logic_step(&s, t0 + PDU_CONTROL_TIMEOUT_MS - 1u);
    CHECK(s.out.buzzer);
    control(&s, CTRL_BIT_BUZZER, t0 + PDU_CONTROL_TIMEOUT_MS);
    pdu_logic_step(&s, t0 + PDU_CONTROL_TIMEOUT_MS);
    CHECK(s.out.buzzer);

    /* Silent from boot: never sounds. */
    pdu_logic_init(&s, t0);
    pdu_logic_step(&s, t0);
    CHECK(!s.out.buzzer);
    pdu_logic_step(&s, t0 + PDU_CONTROL_TIMEOUT_MS);
    CHECK(!s.out.buzzer);
}

static void test_bts_current(void)
{
    pdu_bts_is_t r;

    CHECK(BTS_IS_RSENSE_OHMS == 1200u);
    CHECK(BTS_IS_FAULT_MV == 3100u);
    CHECK(BTS_IS_SETTLE_US == 100u);
    CHECK(BTS_U7_CH0_KILIS == 5450u && BTS_U7_CH1_KILIS == 5450u);
    CHECK(BTS_U9_CH0_KILIS == 5450u && BTS_U9_CH1_KILIS == 5450u);
    CHECK(BTS_U8_CH0_KILIS == 670u && BTS_U8_CH1_KILIS == 670u);

    r = pdu_bts_from_mv(0, BTS7008_KILIS_TYP);
    CHECK(!r.fault && r.load_ma == 0u);

    /* 1.2 V * 5450 / 1200 ohm = 5.450 A */
    r = pdu_bts_from_mv(1200, BTS7008_KILIS_TYP);
    CHECK(!r.fault && r.load_ma == 5450u);

    /* 1.2 V * 670 / 1200 ohm = 0.670 A */
    r = pdu_bts_from_mv(1200, BTS7200_KILIS_TYP);
    CHECK(!r.fault && r.load_ma == 670u);

    /* 3.100 V is not over the threshold: 3100 * 5450 / 1200 = 14079 mA */
    r = pdu_bts_from_mv(3100, BTS7008_KILIS_TYP);
    CHECK(!r.fault && r.load_ma == 14079u);

    r = pdu_bts_from_mv(3101, BTS7008_KILIS_TYP);
    CHECK(r.fault && r.load_ma == 0u);

    r = pdu_bts_from_mv(3300, BTS7200_KILIS_TYP);
    CHECK(r.fault && r.load_ma == 0u);

    /* Per-channel factor is what the conversion uses. */
    r = pdu_bts_from_mv(1200, BTS_U8_CH0_KILIS);
    CHECK(!r.fault && r.load_ma == 670u);
}

static void test_itotal_current(void)
{
    CHECK(I_TOTAL_MV_PER_A == 100u);
    CHECK(I_TOTAL_FULL_SCALE_MA == 33000u);
    CHECK(I_TOTAL_ZERO_OFFSET_MV == 0);

    /* I(A) = raw * 33 / 4095 */
    CHECK(pdu_itotal_raw_to_ma(0, 0) == 0u);
    CHECK(pdu_itotal_raw_to_ma(4095, 0) == 33000u);
    CHECK(pdu_itotal_raw_to_ma(2048, 0) == 16504u);  /* 16504.03 mA */
    CHECK(pdu_itotal_raw_to_ma(124, 0) == 999u);     /* 99.9 mV = 0.999 A */
    CHECK(pdu_itotal_raw_to_ma(1241, 0) == 10001u);  /* 1.0001 V = 10.001 A */
    CHECK(pdu_itotal_raw_to_ma(5000, 0) == 33000u);  /* clamped */

    /* Zero offset: 10 mA per mV at 100 mV/A, never below 0. */
    CHECK(pdu_itotal_raw_to_ma(1241, 5) == 9951u);
    CHECK(pdu_itotal_raw_to_ma(1241, -3) == 10031u);
    CHECK(pdu_itotal_raw_to_ma(4, 5) == 0u);          /* 32 mA - 50 mA */
    CHECK(pdu_itotal_raw_to_ma(0, -3) == 30u);
}

static void test_timeout_drs_buzzer_brake(uint32_t t0)
{
    pdu_logic_t s;
    const uint32_t back = t0 + PDU_CONTROL_TIMEOUT_MS + 50u;

    pdu_logic_init(&s, t0);
    control(&s, CTRL_BIT_BRAKE_LIGHT | CTRL_BIT_BUZZER | CTRL_BIT_DRS, t0);
    pdu_logic_step(&s, t0);
    CHECK(s.out.brake_light && s.out.buzzer && s.out.drs_open && !s.out.pump);
    CHECK(pdu_drs_pulse_us(s.out.drs_open) == DRS_PULSE_OPEN_US);

    pdu_logic_step(&s, t0 + PDU_CONTROL_TIMEOUT_MS - 1u);
    CHECK(s.out.brake_light && s.out.buzzer && s.out.drs_open && !s.out.pump);

    pdu_logic_step(&s, t0 + PDU_CONTROL_TIMEOUT_MS);
    CHECK(s.out.brake_light);                       /* last command kept */
    CHECK(!s.out.buzzer);                           /* forced off */
    CHECK(!s.out.drs_open);                         /* forced closed */
    CHECK(pdu_drs_pulse_us(s.out.drs_open) == DRS_PULSE_CLOSED_US);
    CHECK(s.out.pump && !s.out.rad_fan);            /* cooling starts, staggered */

    /* ECU returns: buzzer, DRS and cooling follow the bits again. */
    control(&s, CTRL_BIT_BRAKE_LIGHT | CTRL_BIT_BUZZER | CTRL_BIT_DRS, back);
    pdu_logic_step(&s, back);
    CHECK(s.out.brake_light && s.out.buzzer && s.out.drs_open);
    CHECK(!s.out.pump && !s.out.rad_fan && !s.out.bat_fan);
}

static void test_timeout_brake_off(uint32_t t0)
{
    pdu_logic_t s;
    uint8_t frame[8];

    pdu_logic_init(&s, t0);
    control(&s, 0, t0);
    pdu_logic_step(&s, t0);
    pdu_logic_step(&s, t0 + PDU_CONTROL_TIMEOUT_MS);
    CHECK(!s.out.brake_light);                      /* off stays off */
    CHECK(!s.out.buzzer && !s.out.drs_open);
    CHECK(s.out.pump);

    /* Current-sense results are not part of PDU_DATA. */
    pdu_logic_set_lv_raw(&s, raw_for_cv(1250));
    pdu_logic_set_bspd(&s, false, t0 + PDU_CONTROL_TIMEOUT_MS);
    memset(frame, 0xFF, sizeof(frame));
    pdu_logic_pack_data(&s, frame);
    CHECK(frame[4] == 0 && frame[5] == 0 && frame[6] == 0 && frame[7] == 0);
}

static uint8_t bspd_byte(const pdu_logic_t *s)
{
    uint8_t out[8];
    pdu_logic_pack_data(s, out);
    return out[3];
}

/* Feed a constant pin level once per ms over [from, to). */
static void bspd_hold(pdu_logic_t *s, bool high, uint32_t from, uint32_t to)
{
    for (uint32_t t = from; t != to; t++) {
        pdu_logic_set_bspd(s, high, t);
    }
}

static void test_bspd_debounce(uint32_t t0)
{
    pdu_logic_t s;

    /* Boot: no fault until the pin has been seen high long enough. */
    pdu_logic_init(&s, t0);
    CHECK(!s.bspd_fault && !s.bspd_pin_high && bspd_byte(&s) == 0x00);
    pdu_logic_set_bspd(&s, true, t0);
    CHECK(s.bspd_pin_high && !s.bspd_fault && bspd_byte(&s) == 0x00);

    /* Sustained high: reported exactly at the threshold, not a tick before. */
    bspd_hold(&s, true, t0 + 1u, t0 + BSPD_DEBOUNCE_MS);
    CHECK(!s.bspd_fault);
    pdu_logic_set_bspd(&s, true, t0 + BSPD_DEBOUNCE_MS);
    CHECK(s.bspd_fault && bspd_byte(&s) == 0x01);
    bspd_hold(&s, true, t0 + BSPD_DEBOUNCE_MS, t0 + BSPD_DEBOUNCE_MS + 100u);
    CHECK(s.bspd_fault);

    /* A single low sample clears the fault immediately. */
    uint32_t t = t0 + BSPD_DEBOUNCE_MS + 100u;
    pdu_logic_set_bspd(&s, false, t);
    CHECK(!s.bspd_fault && !s.bspd_pin_high && bspd_byte(&s) == 0x00);

    /* A high glitch shorter than the debounce is never reported. */
    t += 1u;
    bspd_hold(&s, true, t, t + BSPD_DEBOUNCE_MS - 1u);
    CHECK(!s.bspd_fault);
    pdu_logic_set_bspd(&s, false, t + BSPD_DEBOUNCE_MS - 1u);
    CHECK(!s.bspd_fault && bspd_byte(&s) == 0x00);

    /* A low sample restarts the timer: high again needs the full time. */
    t += BSPD_DEBOUNCE_MS;
    bspd_hold(&s, true, t, t + BSPD_DEBOUNCE_MS - 1u);
    pdu_logic_set_bspd(&s, false, t + BSPD_DEBOUNCE_MS - 1u);
    const uint32_t restart = t + BSPD_DEBOUNCE_MS;
    pdu_logic_set_bspd(&s, true, restart);
    pdu_logic_set_bspd(&s, true, restart + BSPD_DEBOUNCE_MS - 1u);
    CHECK(!s.bspd_fault);                           /* would have tripped without the reset */
    pdu_logic_set_bspd(&s, true, restart + BSPD_DEBOUNCE_MS);
    CHECK(s.bspd_fault);

    /* Several samples within one tick count as one instant. */
    pdu_logic_init(&s, t0);
    pdu_logic_set_bspd(&s, true, t0);
    pdu_logic_set_bspd(&s, true, t0);
    pdu_logic_set_bspd(&s, true, t0);
    CHECK(!s.bspd_fault);
}

int main(void)
{
    test_lv_conversion();
    test_lv_hysteresis();
    test_lv_invalid_is_fault();
    test_data_frame();
    test_brake_and_drs();
    test_short_frame();
    test_cooling_stagger();
    test_cooling_failsafe(0);
    test_cooling_failsafe(0xFFFFFF00u);             /* across the 32-bit tick wrap */
    test_buzzer_follows_bit();
    test_buzzer_timeout_forces_off(0);
    test_buzzer_timeout_forces_off(0xFFFFFF00u);    /* across the 32-bit tick wrap */
    test_bts_current();
    test_itotal_current();
    test_timeout_drs_buzzer_brake(0);
    test_timeout_drs_buzzer_brake(0xFFFFFF00u);
    test_timeout_brake_off(0);
    test_timeout_brake_off(0xFFFFF800u);
    test_bspd_debounce(0);
    test_bspd_debounce(0xFFFFFFF0u);                /* across the 32-bit tick wrap */

    if (failures != 0) {
        printf("%d check(s) failed\n", failures);
        return 1;
    }
    printf("All PDU logic tests passed\n");
    return 0;
}
