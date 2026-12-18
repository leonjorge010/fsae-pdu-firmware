// #ifndef FAN_H
// #define FAN_H

// #include "pins.h"
// #include "canbus.h"

void setupFans() {
    // Start with fans "off" and set direction to FORWARD.
    digitalWrite(BATTERY_FAN_RELAY, LOW);
    digitalWrite(COOLING_RELAY, LOW);
}
void controlFans() {
    if ((PDU_CONTROL[0] & 0x04) != 0x00)
    {
        //turn fans on
        digitalWrite(BATTERY_FAN_RELAY, HIGH);
        digitalWrite(COOLING_RELAY, HIGH);
    }
    else
    {
        //turn fans off
        digitalWrite(BATTERY_FAN_RELAY, LOW);
        digitalWrite(COOLING_RELAY, LOW);
    }

    //bypass and keep on for testing
    //turn fans on
    // digitalWrite(BATTERY_FAN_RELAY, HIGH);
    // digitalWrite(COOLING_RELAY, HIGH);
}

// void checkFans() {
//     if (FRAME_control[7] == 1 && !FAN_ENABLE) {
//         FAN_ENABLE = true;
//         controlFans();
//     } else if (FRAME_control[7] == 0 && FAN_ENABLE) {
//         FAN_ENABLE = false;
//         controlFans();
//     }
// }

// #endif // FAN_H
