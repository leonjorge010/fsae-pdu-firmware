/*
 * pdu_can.c - FDCAN1 glue. Polled, never blocks.
 *
 * Replaces the MCP2515 (SPI) controller of the Arduino PDU with the
 * STM32G0B1's internal FDCAN running classic CAN through a TCAN1044.
 */
#include "pdu_can.h"

#include "main.h"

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

    while (HAL_FDCAN_GetRxFifoFillLevel(&hfdcan1, FDCAN_RX_FIFO0) > 0u) {
        if (HAL_FDCAN_GetRxMessage(&hfdcan1, FDCAN_RX_FIFO0, &rx, data) != HAL_OK) {
            return false;
        }
        if (rx.IdType == FDCAN_STANDARD_ID && rx.Identifier == PDU_CONTROL_ID &&
            rx.RxFrameType == FDCAN_DATA_FRAME) {
            /* Classic CAN: the HAL's DLC code equals the byte count (0-8). */
            *len = (uint8_t)(rx.DataLength > 8u ? 8u : rx.DataLength);
            return true;
        }
    }
    return false;
}

bool pdu_can_send_data(const uint8_t data[8])
{
    FDCAN_TxHeaderTypeDef tx = {0};

    if (HAL_FDCAN_GetTxFifoFreeLevel(&hfdcan1) == 0u) {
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
    /* On bus-off the controller sets CCCR.INIT and stops. Clearing INIT
     * starts the standard recovery (128 x 11 recessive bits), after which
     * it rejoins the bus on its own. */
    if (pdu_can_is_bus_off() && (hfdcan1.Instance->CCCR & FDCAN_CCCR_INIT) != 0u) {
        CLEAR_BIT(hfdcan1.Instance->CCCR, FDCAN_CCCR_INIT);
    }
}
