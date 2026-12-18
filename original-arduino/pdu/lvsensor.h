// LV Voltage Sensor Code
// ADC reads 0-5V through voltage divider; max expected battery voltage ~15V.
// Fault threshold: 11.5V (minimum operating voltage).

const float LV_FAULT_THRESHOLD = 11.5f;

void read_LV_Voltage() {
    int raw = analogRead(LV_SENSOR_PIN);

    float lvVoltage = (raw / 1023.0f) * 15.0f;

    Serial.print("LV Voltage: ");
    Serial.println(lvVoltage, 2);

    // Pack as 16-bit little-endian integer (×100) into PDU_DATA[0:1]
    int lvVoltageInt = (int)(lvVoltage * 100);
    PDU_DATA[0] = (uint8_t)(lvVoltageInt & 0xFF);
    PDU_DATA[1] = (uint8_t)((lvVoltageInt >> 8) & 0xFF);

    if (lvVoltage < LV_FAULT_THRESHOLD) {
        Serial.println("Warning: Low LV Voltage Detected!");
        PDU_DATA[2] = 0x01;
    } else {
        PDU_DATA[2] = 0x00;
    }
}
