/*
 * pdu_can.c - FDCAN1 glue. Polled, never blocks.
 *
 * Replaces the MCP2515 (SPI) controller of the Arduino PDU with the
 * STM32G0B1's internal FDCAN running classic CAN through a TCAN1044.
 */
#include "pdu_can.h"

#include <string.h>

#include "main.h"

/* HAL v1.4.7 stores a classic DLC as the byte count (FDCAN_DLC_BYTES_8 == 8)
 * and shifts it by 16 when it writes the TX element. NominalTimeSeg* values
 * are time quanta; the HAL subtracts 1 for the NBTP fields.
 * Kernel clock is PCLK1 with CKDIV = 1: 64 MHz / 4 / 32 tq = 500 kbit/s,
 * sample point (1 + 27) / 32 = 87.5 %. */
_Static_assert(FDCAN_DLC_BYTES_8 == 8u, "classic DLC code is the byte count");
_Static_assert(CAN_NOMINAL_PRESCALER * (1u + CAN_NOMINAL_TSEG1 + CAN_NOMINAL_TSEG2) == 128u,
               "64 MHz kernel / 128 = 500 kbit/s");
_Static_assert((1u + CAN_NOMINAL_TSEG1) * 1000u /
                   (1u + CAN_NOMINAL_TSEG1 + CAN_NOMINAL_TSEG2) == 875u,
               "sample point is 87.5%");
_Static_assert(CAN_NOMINAL_SJW <= CAN_NOMINAL_TSEG2, "SJW must not exceed time segment 2");

void pdu_can_start(void)
{
    FDCAN_FilterTypeDef filter = {0};

    filter.IdType = FDCAN_STANDARD_ID;
    filter.FilterIndex = 0;
    filter.FilterType = FDCAN_FILTER_MASK;
    filter.FilterConfig = FDCAN_FILTER_TO_RXFIFO0;
    filter.FilterID1 = PDU_CONTROL_ID;
    filter.FilterID2 = 0x7FFu;   /* exact match on all 11 bits */
    if (HAL_FDCAN_ConfigFilter(&hfdcan1, &filter) != HAL_OK) {
        Error_Handler();
    }

    /* Drop everything that does not match, and all remote frames. */
    if (HAL_FDCAN_ConfigGlobalFilter(&hfdcan1, FDCAN_REJECT, FDCAN_REJECT,
                                     FDCAN_REJECT_REMOTE, FDCAN_REJECT_REMOTE) != HAL_OK) {
        Error_Handler();
    }

    if (HAL_FDCAN_Start(&hfdcan1) != HAL_OK) {
        Error_Handler();
    }
}

bool pdu_can_receive_control(uint8_t data[8], uint8_t *len)
{
    FDCAN_RxHeaderTypeDef rx;
    /* HAL_FDCAN_GetRxMessage copies DLCtoBytes[dlc] bytes (up to 64). Classic
     * frames are at most 8, but the copy must not run into a short buffer. */
    uint8_t raw[64];

    while (HAL_FDCAN_GetRxFifoFillLevel(&hfdcan1, FDCAN_RX_FIFO0) > 0u) {
        if (HAL_FDCAN_GetRxMessage(&hfdcan1, FDCAN_RX_FIFO0, &rx, raw) != HAL_OK) {
            return false;
        }
        if (rx.IdType == FDCAN_STANDARD_ID && rx.Identifier == PDU_CONTROL_ID &&
            rx.RxFrameType == FDCAN_DATA_FRAME && rx.FDFormat == FDCAN_CLASSIC_CAN &&
            rx.DataLength <= 8u) {
            const uint8_t n = (uint8_t)rx.DataLength;
            memset(data, 0, 8);
            memcpy(data, raw, n);
            *len = n;
            return true;
        }
    }
    return false;
}

bool pdu_can_send_data(const uint8_t data[8])
{
    FDCAN_TxHeaderTypeDef tx = {0};

    /* While bus-off the FIFO would accept frames that only go out, stale,
     * after recovery. Leave the FIFO empty until the controller is back. */
    if (pdu_can_is_bus_off() || HAL_FDCAN_GetTxFifoFreeLevel(&hfdcan1) == 0u) {
        return false;
    }

    tx.Identifier = PDU_DATA_ID;
    tx.IdType = FDCAN_STANDARD_ID;
    tx.TxFrameType = FDCAN_DATA_FRAME;
    tx.DataLength = FDCAN_DLC_BYTES_8;
    tx.ErrorStateIndicator = FDCAN_ESI_ACTIVE;
    tx.BitRateSwitch = FDCAN_BRS_OFF;
    tx.FDFormat = FDCAN_CLASSIC_CAN;
    tx.TxEventFifoControl = FDCAN_NO_TX_EVENTS;
    tx.MessageMarker = 0;

    return HAL_FDCAN_AddMessageToTxFifoQ(&hfdcan1, &tx, data) == HAL_OK;
}

bool pdu_can_is_bus_off(void)
{
    return (hfdcan1.Instance->PSR & FDCAN_PSR_BO) != 0u;
}

void pdu_can_service(void)
{
    /* On bus-off the controller sets CCCR.INIT and stops. Cancel anything
     * still queued, then clear INIT to start the standard recovery
     * (129 x 11 recessive bits). The controller rejoins on its own. */
    if (!pdu_can_is_bus_off()) {
        return;
    }
    (void)HAL_FDCAN_AbortTxRequest(&hfdcan1,
                                   FDCAN_TX_BUFFER0 | FDCAN_TX_BUFFER1 | FDCAN_TX_BUFFER2);
    if ((hfdcan1.Instance->CCCR & FDCAN_CCCR_INIT) != 0u) {
        CLEAR_BIT(hfdcan1.Instance->CCCR, FDCAN_CCCR_INIT);
    }
}
