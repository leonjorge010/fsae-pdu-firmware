/*
 * Host unit tests for vbus_detect.c and usb_gate.c, run against the fake USB
 * and RCC registers in tests/stubs/main.h. `make test` builds this once with
 * USB_DEVICE_ENABLE = 0 (the shipped default) and once with 1.
 */
#include <stdio.h>

#include "main.h"
#include "usb_gate.h"
#include "vbus_detect.h"

static int failures;

#define CHECK(cond)                                                     \
    do {                                                                \
        if (!(cond)) {                                                  \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);      \
            failures++;                                                 \
        }                                                               \
    } while (0)

#define OTHER_BCDR_BITS 0x0000000Fu

USB_DRD_TypeDef fake_usb;
RCC_TypeDef fake_rcc;

static bool dppu(void)
{
    return (fake_usb.BCDR & USB_BCDR_DPPU) != 0u;
}

/* Feed a constant pin level once per ms over [from, to). */
static void hold(vbus_detect_t *v, bool high, uint32_t from, uint32_t to)
{
    for (uint32_t t = from; t != to; t++) {
        vbus_detect_update(v, high, t);
    }
}

static void test_vbus_debounce(uint32_t t0)
{
    vbus_detect_t v = {true, 123u, true};

    vbus_detect_init(&v);
    CHECK(!v.vbus_present && !v.pin_high);

    /* Sustained high: present exactly at the threshold, not a tick before. */
    hold(&v, true, t0, t0 + VBUS_DEBOUNCE_MS);
    CHECK(v.pin_high && !v.vbus_present);
    vbus_detect_update(&v, true, t0 + VBUS_DEBOUNCE_MS);
    CHECK(v.vbus_present);
    hold(&v, true, t0 + VBUS_DEBOUNCE_MS, t0 + VBUS_DEBOUNCE_MS + 100u);
    CHECK(v.vbus_present);

    /* One low sample clears it at once. */
    uint32_t t = t0 + VBUS_DEBOUNCE_MS + 100u;
    vbus_detect_update(&v, false, t);
    CHECK(!v.vbus_present && !v.pin_high);

    /* A bounce restarts the timer: each high needs the full time again. */
    t += 1u;
    hold(&v, true, t, t + VBUS_DEBOUNCE_MS);
    CHECK(!v.vbus_present);
    vbus_detect_update(&v, false, t + VBUS_DEBOUNCE_MS);
    CHECK(!v.vbus_present);
    t += VBUS_DEBOUNCE_MS + 1u;
    hold(&v, true, t, t + VBUS_DEBOUNCE_MS);
    CHECK(!v.vbus_present);
    vbus_detect_update(&v, true, t + VBUS_DEBOUNCE_MS);
    CHECK(v.vbus_present);

    /* Contact bounce every ms never gets through. */
    vbus_detect_init(&v);
    for (uint32_t i = 0; i < 10u * VBUS_DEBOUNCE_MS; i++) {
        vbus_detect_update(&v, (i & 1u) == 0u, t0 + i);
        CHECK(VBUS_DEBOUNCE_MS == 1u || !v.vbus_present);
    }

    /* Many samples within one tick count as one instant. */
    vbus_detect_init(&v);
    for (unsigned i = 0; i < 1000u; i++) {
        vbus_detect_update(&v, true, t0);
    }
    CHECK(!v.vbus_present);
}

#if USB_DEVICE_ENABLE
static void test_gate(void)
{
    /* Clock off: registers are left alone. */
    fake_rcc.APBENR1 = 0u;
    fake_rcc.APBRSTR1 = 0u;
    fake_usb.BCDR = 0u;
    usb_gate_init();
    usb_connect_update(true);
    CHECK(fake_usb.BCDR == 0u);
    CHECK(fake_rcc.APBENR1 == 0u && fake_rcc.APBRSTR1 == 0u);   /* the stack owns these */

    /* Clock on but USB held in reset: registers are left alone. */
    fake_rcc.APBENR1 = RCC_APBENR1_USBEN;
    fake_rcc.APBRSTR1 = RCC_APBRSTR1_USBRST;
    fake_usb.BCDR = USB_BCDR_DPPU | OTHER_BCDR_BITS;
    usb_connect_update(true);
    CHECK(fake_usb.BCDR == (USB_BCDR_DPPU | OTHER_BCDR_BITS));
    usb_connect_update(false);
    CHECK(fake_usb.BCDR == (USB_BCDR_DPPU | OTHER_BCDR_BITS));

    /* Clock on, reset released: init disconnects, then DPPU follows VBUS
     * and only DPPU. */
    fake_rcc.APBRSTR1 = 0u;
    fake_usb.BCDR = USB_BCDR_DPPU | OTHER_BCDR_BITS;
    usb_gate_init();
    CHECK(fake_usb.BCDR == OTHER_BCDR_BITS);
    usb_connect_update(false);
    CHECK(fake_usb.BCDR == OTHER_BCDR_BITS);
    usb_connect_update(true);
    CHECK(fake_usb.BCDR == (USB_BCDR_DPPU | OTHER_BCDR_BITS));
    usb_connect_update(true);
    CHECK(fake_usb.BCDR == (USB_BCDR_DPPU | OTHER_BCDR_BITS));
    usb_connect_update(false);
    CHECK(fake_usb.BCDR == OTHER_BCDR_BITS);

    /* DPPU set behind the gate without VBUS is taken back. */
    fake_usb.BCDR |= USB_BCDR_DPPU;
    usb_connect_update(false);
    CHECK(!dppu());

    CHECK(fake_rcc.APBENR1 == RCC_APBENR1_USBEN && fake_rcc.APBRSTR1 == 0u);
}
#else
static void test_gate(void)
{
    /* Init leaves USB in reset with its clock off, other bits untouched. */
    fake_rcc.APBENR1 = 0xFFFFFFFFu;
    fake_rcc.APBRSTR1 = 0u;
    fake_usb.BCDR = 0u;
    usb_gate_init();
    CHECK(fake_rcc.APBENR1 == ~RCC_APBENR1_USBEN);
    CHECK(fake_rcc.APBRSTR1 == RCC_APBRSTR1_USBRST);

    /* VBUS never connects, even with the clock on. */
    for (unsigned i = 0; i < 100u; i++) {
        fake_rcc.APBENR1 = (i & 2u) ? RCC_APBENR1_USBEN : 0u;
        usb_connect_update((i & 1u) != 0u);
        CHECK(fake_usb.BCDR == 0u);
    }
}
#endif

/* Plug, bounce and unplug through both modules, as pdu_app_run does it. */
static void test_pin_to_dppu(uint32_t t0)
{
    vbus_detect_t v;
    const uint32_t plug = t0 + 50u;
    const uint32_t settled = plug + 6u;     /* bounces: high, low, ... low */
    const uint32_t unplug = settled + 200u;

    vbus_detect_init(&v);
    fake_rcc.APBENR1 = RCC_APBENR1_USBEN;
    fake_usb.BCDR = 0u;
    for (uint32_t t = t0; t != unplug + 50u; t++) {
        const bool bouncing = (uint32_t)(t - plug) < 6u;
        const bool solid = (uint32_t)(t - settled) < 200u;
        const bool pin = solid || (bouncing && ((t - plug) & 1u) == 0u);
        const bool expect = USB_DEVICE_ENABLE && solid &&
                            (uint32_t)(t - settled) >= VBUS_DEBOUNCE_MS;

        vbus_detect_update(&v, pin, t);
        usb_connect_update(v.vbus_present);
        CHECK(dppu() == expect);
    }
}

int main(void)
{
    test_vbus_debounce(0);
    test_vbus_debounce(0xFFFFFFF0u);                /* across the 32-bit tick wrap */
    test_gate();
    test_pin_to_dppu(0);
    test_pin_to_dppu(0xFFFFFFC0u);

    if (failures != 0) {
        printf("%d check(s) failed\n", failures);
        return 1;
    }
    printf("All VBUS/USB gate tests passed (usb_device=%d)\n", USB_DEVICE_ENABLE);
    return 0;
}
