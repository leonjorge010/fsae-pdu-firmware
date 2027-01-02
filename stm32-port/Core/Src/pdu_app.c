/*
 * pdu_app.c - PDU main loop: receive PDU_CONTROL, read sensors, drive the
 * BTS outputs and DRS servo, send PDU_DATA at 10 Hz.
 *
 * Replaces loop() in the original pdu.ino.
 */
#include "pdu_app.h"

#include "debug_uart.h"
#include "main.h"
#include "pdu_can.h"
#include "pdu_logic.h"
#include "pdu_sense.h"
#include "usb_gate.h"
#include "vbus_detect.h"

static pdu_logic_t pdu;
static vbus_detect_t vbus;
static uint32_t last_data_tx_ms;
static uint32_t last_debug_ms;
static uint32_t last_led_ms;

/* Raw pin, active high (pdu_config.h): the board's 100k pull-up makes an
 * unplugged cable read high = fault. pdu_logic_set_bspd debounces it. */
static bool read_bspd_pin_high(void)
{
    return HAL_GPIO_ReadPin(BSPD_FAULT_PORT, BSPD_FAULT_PIN) == GPIO_PIN_SET;
}

static void write_pin(GPIO_TypeDef *port, uint16_t pin, bool on)
{
    HAL_GPIO_WritePin(port, pin, on ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

#if BUZZER_PASSIVE_PWM
/* HAL_TIM_PWM_Start fails unless the channel is READY, so the square wave is
 * started on the rising edge and stopped on the falling edge. PWM mode
 * preloads the compare register, so writing 0 does not silence the pin until
 * the next update. While the buzzer is off the channel is stopped and the
 * pin is a GPIO held low, including at boot. */
static bool buzzer_pwm_on;
static bool buzzer_held_low;

static void buzzer_pin_gpio_low(void)
{
    GPIO_InitTypeDef init = {0};

    HAL_GPIO_WritePin(BUZZER_PORT, BUZZER_PIN, GPIO_PIN_RESET);
    init.Pin = BUZZER_PIN;
    init.Mode = GPIO_MODE_OUTPUT_PP;
    init.Pull = GPIO_NOPULL;
    init.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(BUZZER_PORT, &init);
}

static void buzzer_pin_af(void)
{
    GPIO_InitTypeDef init = {0};

    init.Pin = BUZZER_PIN;
    init.Mode = GPIO_MODE_AF_PP;
    init.Pull = GPIO_NOPULL;
    init.Speed = GPIO_SPEED_FREQ_LOW;
    init.Alternate = BUZZER_TIM_AF;
    HAL_GPIO_Init(BUZZER_PORT, &init);
}

static void apply_buzzer(bool on)
{
    if (on) {
        const uint32_t half = (__HAL_TIM_GET_AUTORELOAD(&htim_buzzer) + 1u) / 2u;

        if (buzzer_pwm_on) {
            return;
        }
        if (half == 0u) {
            Error_Handler();
        }
        /* Load the compare preload while the pin is still a GPIO, then
         * start the channel, then connect the pin. The first edge is the
         * square wave, not a preload of 0 and not a floating input. */
        __HAL_TIM_SET_COMPARE(&htim_buzzer, BUZZER_TIM_CHANNEL, half);
        htim_buzzer.Instance->EGR = TIM_EGR_UG;
        __HAL_TIM_CLEAR_FLAG(&htim_buzzer, TIM_FLAG_UPDATE);
        if (HAL_TIM_PWM_Start(&htim_buzzer, BUZZER_TIM_CHANNEL) != HAL_OK) {
            Error_Handler();
        }
        buzzer_pin_af();
        buzzer_pwm_on = true;
        buzzer_held_low = false;
        return;
    }

    if (buzzer_pwm_on) {
        if (HAL_TIM_PWM_Stop(&htim_buzzer, BUZZER_TIM_CHANNEL) != HAL_OK) {
            Error_Handler();
        }
        __HAL_TIM_SET_COMPARE(&htim_buzzer, BUZZER_TIM_CHANNEL, 0u);
        buzzer_pwm_on = false;
    }
    if (!buzzer_held_low) {
        buzzer_pin_gpio_low();
        buzzer_held_low = true;
    }
}
#endif

static void apply_outputs(const pdu_outputs_t *out)
{
    write_pin(PUMP_PORT, PUMP_PIN, out->pump);
    write_pin(RAD_FAN_PORT, RAD_FAN_PIN, out->rad_fan);
    write_pin(BAT_FAN_PORT, BAT_FAN_PIN, out->bat_fan);
    write_pin(BRAKE_LIGHT_PORT, BRAKE_LIGHT_PIN, out->brake_light);

#if BUZZER_PASSIVE_PWM
    apply_buzzer(out->buzzer);
#else
    write_pin(BUZZER_PORT, BUZZER_PIN, out->buzzer);
#endif

    __HAL_TIM_SET_COMPARE(&htim_drs, DRS_TIM_CHANNEL, pdu_drs_pulse_us(out->drs_open));
}

static void debug_report(uint32_t now)
{
#if DEBUG_PRINT_ENABLE
    const pdu_bts_sense_t *bts = pdu_sense_bts();
    debug_printf("t=%lu ctrl=0x%02X%s lv=%u.%02uV lvf=%u bspd=%u(pin=%u) "
                 "out[pump=%u rad=%u bat=%u brake=%u buzz=%u drs=%u] can%s\r\n",
                 (unsigned long)now, pdu.control[0],
                 pdu_logic_control_timed_out(&pdu, now) ? "(timeout)" : "",
                 pdu.lv_cv / 100u, pdu.lv_cv % 100u, pdu.lv_fault,
                 pdu.bspd_fault, pdu.bspd_pin_high,
                 pdu.out.pump, pdu.out.rad_fan, pdu.out.bat_fan,
                 pdu.out.brake_light, pdu.out.buzzer, pdu.out.drs_open,
                 pdu_can_is_bus_off() ? "=BUS-OFF" : "=ok");
    debug_printf("  IS mV/mA/flt U7[%u %lu %u][%u %lu %u]"
                 " U8[%u %lu %u][%u %lu %u] U9[%u %lu %u][%u %lu %u]\r\n",
                 bts->is_mv[BTS_U7][0], (unsigned long)bts->load_ma[BTS_U7][0],
                 (unsigned)bts->fault[BTS_U7][0],
                 bts->is_mv[BTS_U7][1], (unsigned long)bts->load_ma[BTS_U7][1],
                 (unsigned)bts->fault[BTS_U7][1],
                 bts->is_mv[BTS_U8][0], (unsigned long)bts->load_ma[BTS_U8][0],
                 (unsigned)bts->fault[BTS_U8][0],
                 bts->is_mv[BTS_U8][1], (unsigned long)bts->load_ma[BTS_U8][1],
                 (unsigned)bts->fault[BTS_U8][1],
                 bts->is_mv[BTS_U9][0], (unsigned long)bts->load_ma[BTS_U9][0],
                 (unsigned)bts->fault[BTS_U9][0],
                 bts->is_mv[BTS_U9][1], (unsigned long)bts->load_ma[BTS_U9][1],
                 (unsigned)bts->fault[BTS_U9][1]);
    const uint16_t itotal_raw = pdu_sense_itotal_raw();
    debug_printf("  I_total=%lumA(raw=%u) pgood=%u brake_pressed=%u vbus=%u\r\n",
                 (unsigned long)pdu_itotal_raw_to_ma(itotal_raw, I_TOTAL_ZERO_OFFSET_MV),
                 itotal_raw,
                 HAL_GPIO_ReadPin(PGOOD_PORT, PGOOD_PIN) == GPIO_PIN_SET,
                 HAL_GPIO_ReadPin(BRAKE_PRESSED_PORT, BRAKE_PRESSED_PIN) == GPIO_PIN_SET,
                 vbus.vbus_present);
#else
    (void)now;
#endif
}

void pdu_app_init(void)
{
    const uint32_t now = HAL_GetTick();

    pdu_logic_init(&pdu, now);
    apply_outputs(&pdu.out);
    vbus_detect_init(&vbus);
    usb_gate_init();

    if (HAL_TIM_PWM_Start(&htim_drs, DRS_TIM_CHANNEL) != HAL_OK) {
        Error_Handler();
    }

    pdu_sense_start();
    pdu_can_start();

    last_data_tx_ms = now;
    last_debug_ms = now;
    last_led_ms = now;
    debug_printf("\r\nPDU STM32G0B1 start (pins: %s)\r\n",
#ifdef BOARD_PINS_CONFIRMED
                 "confirmed, schematic 2027-01-01"
#else
                 "UNCONFIRMED"
#endif
    );
}

void pdu_app_run(void)
{
    const uint32_t now = HAL_GetTick();
    uint8_t rx[8];
    uint8_t len;

    while (pdu_can_receive_control(rx, &len)) {
        pdu_logic_on_control(&pdu, rx, len, now);
    }
    pdu_can_service();

    if (pdu_sense_poll(now)) {
        pdu_logic_set_lv_raw(&pdu, pdu_sense_lv_raw());
    }
    pdu_logic_set_bspd(&pdu, read_bspd_pin_high(), now);

    pdu_logic_step(&pdu, now);
    apply_outputs(&pdu.out);

    /* A full TX FIFO or a bus-off returns false. Keep the deadline so the
     * next loop retries with a fresh payload instead of skipping 100 ms. */
    if ((uint32_t)(now - last_data_tx_ms) >= PDU_DATA_PERIOD_MS) {
        uint8_t data[8];
        pdu_logic_pack_data(&pdu, data);
        if (pdu_can_send_data(data)) {
            last_data_tx_ms = now;
        }
    }

    vbus_detect_update(&vbus, HAL_GPIO_ReadPin(VBUS_DETECT_PORT, VBUS_DETECT_PIN) == GPIO_PIN_SET,
                       now);
    usb_connect_update(vbus.vbus_present);

    if ((uint32_t)(now - last_debug_ms) >= DEBUG_PRINT_PERIOD_MS) {
        last_debug_ms = now;
        debug_report(now);
    }

    if ((uint32_t)(now - last_led_ms) >= STATUS_LED_TOGGLE_MS) {
        last_led_ms = now;
        HAL_GPIO_TogglePin(STATUS_LED_PORT, STATUS_LED_PIN);
    }
}
