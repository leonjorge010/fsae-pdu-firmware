/*
 * pdu_sense.c - ADC1 sequencing for the LV divider and BTS IS pins.
 *
 * Every SENSE_PERIOD_MS one software-triggered sequence converts
 * LV, U7 IS, U8 IS, U9 IS (ranks 1-4, set up in MX_ADC1_Init). Auto-wait
 * mode holds each conversion until the previous result has been read, so
 * results are collected across main-loop passes without blocking.
 *
 * Each BTS has one IS pin shared by its two channels; DSEL picks the
 * channel. DSEL flips after every sequence, so each channel is read every
 * second sequence and IS has a whole period to settle after the switch.
 */
#include "pdu_sense.h"

#include "main.h"

#define SEQ_LEN 4u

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

#if BTS_IS_RESISTOR_OHMS != 0
static const uint32_t bts_kilis[BTS_COUNT] = {
    BTS7008_KILIS, BTS7200_KILIS, BTS7008_KILIS,
};
#endif

static void set_dsel(uint8_t channel)
{
#if BOARD_HAS_BTS_DIAG_CTRL
    const GPIO_PinState level = channel ? GPIO_PIN_SET : GPIO_PIN_RESET;
    HAL_GPIO_WritePin(U7_DSEL_PORT, U7_DSEL_PIN, level);
    HAL_GPIO_WritePin(U8_DSEL_PORT, U8_DSEL_PIN, level);
    HAL_GPIO_WritePin(U9_DSEL_PORT, U9_DSEL_PIN, level);
#else
    (void)channel;
#endif
}

void pdu_sense_start(void)
{
#if BOARD_HAS_BTS_DIAG_CTRL
    /* Enable the IS outputs of all three BTS devices. */
    HAL_GPIO_WritePin(U7_DEN_PORT, U7_DEN_PIN, GPIO_PIN_SET);
    HAL_GPIO_WritePin(U8_DEN_PORT, U8_DEN_PIN, GPIO_PIN_SET);
    HAL_GPIO_WritePin(U9_DEN_PORT, U9_DEN_PIN, GPIO_PIN_SET);
#endif
    dsel_channel = 0;
    set_dsel(dsel_channel);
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
        bts.is_mv[dev][dsel_channel] = mv;
#if BTS_IS_RESISTOR_OHMS != 0
        /* I_load = V_IS / R_IS * kILIS, in mA */
        bts.load_ma[dev][dsel_channel] =
            (uint32_t)(((uint64_t)mv * bts_kilis[dev]) / BTS_IS_RESISTOR_OHMS);
#endif
    }
#if BOARD_HAS_BTS_DIAG_CTRL
    dsel_channel ^= 1u;
    set_dsel(dsel_channel);
#endif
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
