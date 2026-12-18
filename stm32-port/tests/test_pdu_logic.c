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
    pdu_logic_set_bspd(&s, true);
    memset(out, 0xAA, sizeof(out));
    pdu_logic_pack_data(&s, out);

    CHECK(s.lv_cv == 1105);
    CHECK(out[0] == 0x51 && out[1] == 0x04);        /* little-endian */
    CHECK(out[2] == 0x01);                          /* LV fault */
    CHECK(out[3] == 0x01);                          /* BSPD fault */
    CHECK(out[4] == 0 && out[5] == 0 && out[6] == 0 && out[7] == 0);

    pdu_logic_set_bspd(&s, false);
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

static void test_buzzer(void)
{
    pdu_logic_t s;
    pdu_logic_init(&s, 0);

    control(&s, CTRL_BIT_BUZZER, 1000);
    pdu_logic_step(&s, 1000);
    CHECK(s.out.buzzer);
    control(&s, CTRL_BIT_BUZZER, 2999);
    pdu_logic_step(&s, 2999);
    CHECK(s.out.buzzer);
    control(&s, CTRL_BIT_BUZZER, 3000);
    pdu_logic_step(&s, 3000);
    CHECK(!s.out.buzzer);                           /* 2 s one-shot */
    control(&s, CTRL_BIT_BUZZER, 4000);
    pdu_logic_step(&s, 4000);
    CHECK(!s.out.buzzer);                           /* held bit does not re-trigger */

    control(&s, 0, 4100);
    pdu_logic_step(&s, 4100);
    CHECK(!s.out.buzzer);
    control(&s, CTRL_BIT_BUZZER, 4200);
    pdu_logic_step(&s, 4200);
    CHECK(s.out.buzzer);                            /* re-armed after the bit cleared */

    /* Bit drops early: the sound still runs the full 2 s. */
    control(&s, 0, 4300);
    pdu_logic_step(&s, 4300);
    CHECK(s.out.buzzer);
    /* Bit toggles back on during the sound: no restart. */
    control(&s, CTRL_BIT_BUZZER, 4500);
    pdu_logic_step(&s, 4500);
    pdu_logic_step(&s, 6200);
    CHECK(!s.out.buzzer);                           /* ended at 4200 + 2000 */
    pdu_logic_step(&s, 6300);
    CHECK(!s.out.buzzer);                           /* still held: stays silent */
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
    test_buzzer();

    if (failures != 0) {
        printf("%d check(s) failed\n", failures);
        return 1;
    }
    printf("All PDU logic tests passed\n");
    return 0;
}
