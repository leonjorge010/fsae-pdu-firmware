/*
 * pdu_sense.h - non-blocking ADC sampling of the LV divider, the BTS IS
 * current-sense pins and the total-current sense amplifier.
 */
#ifndef PDU_SENSE_H
#define PDU_SENSE_H

#include <stdbool.h>
#include <stdint.h>

enum {
    BTS_U7 = 0,   /* BTS7008-2EPA: ch0 pump, ch1 radiator fan */
    BTS_U8,       /* BTS7200-2EPA: ch0 brake light, ch1 buzzer */
    BTS_U9,       /* BTS7008-2EPA: ch0 battery fan, ch1 spare */
    BTS_COUNT
};

typedef struct {
    uint16_t is_mv[BTS_COUNT][2];    /* IS pin voltage per device/channel */
    uint32_t load_ma[BTS_COUNT][2];  /* 0 while that channel is in fault */
    bool     fault[BTS_COUNT][2];    /* V_IS > 3.1 V: not a current */
} pdu_bts_sense_t;

void pdu_sense_start(void);

/* Run the ADC state machine. Returns true when a new LV average is ready. */
bool pdu_sense_poll(uint32_t now_ms);

/* Averaged raw 12-bit LV reading. */
uint16_t pdu_sense_lv_raw(void);

const pdu_bts_sense_t *pdu_sense_bts(void);

/* Latest raw 12-bit I_TOTAL reading (0 until the first sequence). */
uint16_t pdu_sense_itotal_raw(void);

#endif /* PDU_SENSE_H */
