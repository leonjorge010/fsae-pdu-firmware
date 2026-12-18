/*
 * pdu_can.h - FDCAN1 (classic CAN, 500 kbps) glue for the PDU protocol.
 */
#ifndef PDU_CAN_H
#define PDU_CAN_H

#include <stdbool.h>
#include <stdint.h>

void pdu_can_start(void);

/* Pop one received PDU_CONTROL (0x541) frame. Returns false if none. */
bool pdu_can_receive_control(uint8_t data[8], uint8_t *len);

/* Queue one PDU_DATA (0x540) frame. Returns false if the TX FIFO is full
 * or the controller is bus-off (nothing is queued in that case). */
bool pdu_can_send_data(const uint8_t data[8]);

/* Cancel stale TX and restart the controller after bus-off.
 * Call every main-loop pass. */
void pdu_can_service(void);

bool pdu_can_is_bus_off(void);

#endif /* PDU_CAN_H */
