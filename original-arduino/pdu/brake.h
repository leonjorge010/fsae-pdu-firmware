// #ifndef BRAKE_H
// #define BRAKE_H

// #include "pins.h"
// #include "canbus.h"

void controlBrake() {
    if ((PDU_CONTROL[0] & 0x01) != 0x00) {  // Check if the least significant bit (bit 0) is set for brake light control
        digitalWrite(BRAKE_LIGHT_PWM, 1);
        Serial.println("Brakes On");
    } else {
        digitalWrite(BRAKE_LIGHT_PWM, 0);
        Serial.println("Brakes Off");
    }
}

// #endif // BRAKE_H
