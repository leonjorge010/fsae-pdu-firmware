include <mcp2515_can.h>

mcp2515_can CAN(CAN_CS);

// PDU_CONTROL (0x541): ECU → PDU — commands
// [0] bit0=brake light, bit1=buzzer, bit2=fans, bit3=DRS
const unsigned long PDU_CONTROL_ID = 0x541;
uint8_t PDU_CONTROL[8]{
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
};

// PDU_DATA (0x540): PDU → ECU — sensor feedback
// [0:1] LV battery voltage (little-endian, ×100)
// [2]   LV battery fault (0=OK, 1=low voltage)
// [3]   BSPD fault (0=OK, 1=fault)
const unsigned long PDU_DATA_ID = 0x540;
uint8_t PDU_DATA[8]{
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
};

/*---------------- CAN Message Functions ----------------*/

void FilterMessage(uint8_t buf[8], unsigned long id);
void PrintCANFrame(uint8_t frame[8], unsigned long id);

void ReceiveSingleMessage()
{
  //receive message
  uint8_t len = 0;
  uint8_t buf[8]; //temporary buffer array for all 8 bytes of data

  if(CAN_MSGAVAIL == CAN.checkReceive()) // check if data coming
  {
    CAN.readMsgBuf(&len, buf); // read data,  len: data length, buf: buffered CANBUS frame
    
    unsigned long id = CAN.getCanId(); //read CANBUS ID

    //debugging serial monitor output
    Serial.print(F("Received Data: 0x"));
    Serial.println(id, HEX);
    
    //parse Node Id and Packet ID
    // ParseID(id);

    //continue to filter data, to ensure it is stored in the correct place
    FilterMessage(buf, id);
  }
  else
  {
    Serial.println(F("No data received"));
  }
}

void ReceiveMultipleMessages() {
  while (CAN_MSGAVAIL == CAN.checkReceive()) {  // drain all pending messages
      uint8_t len = 0;
      uint8_t buf[8];
      CAN.readMsgBuf(&len, buf);
      unsigned long id = CAN.getCanId();
      FilterMessage(buf, id);
  }
}

void FilterMessage(uint8_t buf[8], unsigned long id) {
    if (id == PDU_CONTROL_ID) {
        memcpy(PDU_CONTROL, buf, 8);
        Serial.println("Stored in: PDU_CONTROL");
        PrintCANFrame(PDU_CONTROL, PDU_CONTROL_ID);
    } else {
        Serial.println("Error: CANBUS ID does not match");
    }
}

// Send PDU_DATA at 10 Hz (100ms)
const int PDU_SEND_INTERVAL_MS = 100;
unsigned long pdu_send_time = 0;

void sendCANMessage() {
    if (millis() >= pdu_send_time + PDU_SEND_INTERVAL_MS) {
        pdu_send_time += PDU_SEND_INTERVAL_MS;
        CAN.sendMsgBuf(PDU_DATA_ID, 0, 8, PDU_DATA);
    }
}

void setupCAN() {
    Serial.begin(115200);
    while (!Serial) {}
    while (CAN_OK != CAN.begin(CAN_500KBPS)) {
        Serial.println("CAN init failed, retrying");
        delay(100);
    }
    Serial.println("CAN init success");
}

void PrintCANFrame(uint8_t frame[8], unsigned long id) {
    Serial.print("CANBUS ID: 0x");
    Serial.print(id, HEX);
    Serial.print(" : ");
    for (int i = 0; i < 8; i++) {
        Serial.print("0x");
        Serial.print(frame[i], HEX);
        Serial.print(" ");
    }
    Serial.println();
}
