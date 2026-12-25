/*
 * pdu_sense.c - ADC1 sequencing for the LV divider, the BTS IS pins and
 * the total-current sense amplifier.
 *
 * Every SENSE_PERIOD_MS one software-triggered sequence converts
 * LV, U7 IS, U8 IS, U9 IS, I_TOTAL (ranks 1-5, set up in MX_ADC1_Init).
 * The fixed sequencer orders them by channel number (0, 1, 4, 5, 18), see
 * board_pins.h. Auto-wait mode holds each conversion until the previous
 * result has been read, so results are collected across main-loop passes
 * without blocking.
 *
 * Each BTS has one IS pin shared by its two channels; DSEL picks the
 * channel. DSEL flips after every sequence. A conversion does not start
 * until BTS_IS_SETTLE_US has passed since the last DEN or DSEL change.
 * The sample period is much longer than that settle time, so the wait
 * only holds the first sample and a back-to-back restart.
 */
#include "pdu_sense.h"

#include "main.h"
#include "pdu_logic.h"

#define SEQ_LEN ADC_SEQ_LEN
#define SEQ_I_TOTAL (ADC_SEQ_LEN - 1u)
_Static_assert(SEQ_LEN == 5u, "ADC sequence is LV, U7 IS, U8 IS, U9 IS, I_TOTAL");
_Static_assert(SEQ_I_TOTAL < SEQ_LEN, "I_TOTAL index must fit in seq_raw");

static uint32_t last_start_ms;
static uint32_t convert_start_ms;
static bool     converting;
static uint8_t  seq_index;
static uint16_t seq_raw[SEQ_LEN];

static uint16_t lv_hist[LV_AVERAGE_SAMPLES];
static uint8_t  lv_hist_count;
static uint8_t  lv_hist_pos;

static uint8_t         dsel_channel;
static pdu_bts_sense_t bts;
static uint16_t        itotal_raw;

static const uint32_t bts_kilis[BTS_COUNT][2] = {
    { BTS_U7_CH0_KILIS, BTS_U7_CH1_KILIS },
    { BTS_U8_CH0_KILIS, BTS_U8_CH1_KILIS },
    { BTS_U9_CH0_KILIS, BTS_U9_CH1_KILIS },
};

/* Time of the last DEN or DSEL edge, for the non-blocking settle wait.
 * SysTick counts down once per millisecond at SystemCoreClock. */
static uint32_t settle_ms;
static uint32_t settle_val;
static bool     settle_pending;

static void mark_settle(void)
{
    settle_ms = HAL_GetTick();
    settle_val = SysTick->VAL;
    settle_pending = true;
}

static bool settle_done(uint32_t now_ms)
{
    uint32_t elapsed_ms;
    uint32_t val;
    uint32_t load;
    uint32_t cycles;
    uint32_t per_us;

    if (!settle_pending) {
        return true;
    }
    elapsed_ms = now_ms - settle_ms;
    val = SysTick->VAL;
    if (HAL_GetTick() != now_ms) {
        /* The millisecond rolled over while we were reading. */
        elapsed_ms = HAL_GetTick() - settle_ms;
        val = SysTick->VAL;
    }
    /* Two milliseconds is far past a 100 us settle, and it avoids a
     * wrong answer if the counter wrapped more than once. */
    if (elapsed_ms >= 2u) {
        settle_pending = false;
        return true;
    }
    load = SysTick->LOAD + 1u;
    if (elapsed_ms == 0u) {
        cycles = (settle_val >= val) ? (settle_val - val) : 0u;
    } else {
        cycles = settle_val + elapsed_ms * load - val;
    }
    per_us = SystemCoreClock / 1000000u;
    if (per_us == 0u) {
        per_us = 1u;
    }
    if (cycles >= BTS_IS_SETTLE_US * per_us) {
        settle_pending = false;
        return true;
    }
    return false;
}

static void set_dsel(uint8_t channel)
{
    const GPIO_PinState level = channel ? GPIO_PIN_SET : GPIO_PIN_RESET;
    HAL_GPIO_WritePin(U7_DSEL_PORT, U7_DSEL_PIN, level);
    HAL_GPIO_WritePin(U8_DSEL_PORT, U8_DSEL_PIN, level);
    HAL_GPIO_WritePin(U9_DSEL_PORT, U9_DSEL_PIN, level);
}

void pdu_sense_start(void)
{
    /* DEN on, DSEL on channel 0. GPIO init already did this; set it again
     * so the settle timer starts from a known edge. */
    HAL_GPIO_WritePin(U7_DEN_PORT, U7_DEN_PIN, GPIO_PIN_SET);
    HAL_GPIO_WritePin(U8_DEN_PORT, U8_DEN_PIN, GPIO_PIN_SET);
    HAL_GPIO_WritePin(U9_DEN_PORT, U9_DEN_PIN, GPIO_PIN_SET);
    dsel_channel = 0;
    set_dsel(dsel_channel);
    mark_settle();
    last_start_ms = HAL_GetTick() - SENSE_PERIOD_MS;
}

static uint16_t raw_to_mv(uint16_t raw)
{
    return (uint16_t)(((uint32_t)raw * ADC_VREF_MV + ADC_FULL_SCALE / 2u) / ADC_FULL_SCALE);
}

static void store_bts(void)
{
    for (uint32_t dev = 0; dev < BTS_COUNT; dev++) {
        const uint16_t mv = raw_to_mv(seq_raw[1u + dev]);
        const pdu_bts_is_t reading = pdu_bts_from_mv(mv, bts_kilis[dev][dsel_channel]);
        bts.is_mv[dev][dsel_channel] = mv;
        bts.load_ma[dev][dsel_channel] = reading.load_ma;
        bts.fault[dev][dsel_channel] = reading.fault;
    }
    dsel_channel ^= 1u;
    set_dsel(dsel_channel);
    mark_settle();
}

static void store_lv(void)
{
    lv_hist[lv_hist_pos] = seq_raw[0];
    lv_hist_pos = (uint8_t)((lv_hist_pos + 1u) % LV_AVERAGE_SAMPLES);
    if (lv_hist_count < LV_AVERAGE_SAMPLES) {
        lv_hist_count++;
    }
}

bool pdu_sense_poll(uint32_t now_ms)
{
    if (!converting) {
        if (!settle_done(now_ms)) {
            return false;
        }
        if ((uint32_t)(now_ms - last_start_ms) >= SENSE_PERIOD_MS) {
            last_start_ms = now_ms;
            seq_index = 0;
            if (HAL_ADC_Start(&hadc1) == HAL_OK) {
                converting = true;
                convert_start_ms = now_ms;
            }
        }
        return false;
    }

    if ((uint32_t)(now_ms - convert_start_ms) >= ADC_SEQUENCE_TIMEOUT_MS) {
        (void)HAL_ADC_Stop(&hadc1);
        converting = false;
        return false;
    }

    while (seq_index < SEQ_LEN && __HAL_ADC_GET_FLAG(&hadc1, ADC_FLAG_EOC)) {
        seq_raw[seq_index++] = (uint16_t)HAL_ADC_GetValue(&hadc1);
    }
    if (seq_index < SEQ_LEN) {
        return false;
    }

    __HAL_ADC_CLEAR_FLAG(&hadc1, ADC_FLAG_EOS);
    converting = false;
    store_lv();
    store_bts();
    itotal_raw = seq_raw[SEQ_I_TOTAL];
    return true;
}

uint16_t pdu_sense_lv_raw(void)
{
    if (lv_hist_count == 0u) {
        return 0;
    }
    uint32_t sum = 0;
    for (uint8_t i = 0; i < lv_hist_count; i++) {
        sum += lv_hist[i];
    }
    return (uint16_t)((sum + lv_hist_count / 2u) / lv_hist_count);
}

const pdu_bts_sense_t *pdu_sense_bts(void)
{
    return &bts;
}

uint16_t pdu_sense_itotal_raw(void)
{
    return itotal_raw;
}
