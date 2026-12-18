// #ifndef BUZZER_H
// #define BUZZER_H

// #include "pins.h"
// #include "canbus.h"

const int BUZZ_TIME = 2000; // ready-to-drive sound, 2 s (EV.9.7.2 needs 1 to 3 s)

unsigned long buzz_logged_time = 0;
bool hasBuzzed = false;

void sendBuzzerPWR() {
    Serial.println("Buzzer Signal Received.");
    if (hasBuzzed) {
        Serial.println("hasbuzzed");
        if (millis() >= buzz_logged_time + BUZZ_TIME) {
            analogWrite(BUZZER_PWM, 0);
           // resetBuzzer(); removed to avoid resetting hasBuzzed, which is used to track if the buzzer is currently buzzing
            Serial.println("turnoff");
        }
    } else {
        buzz_logged_time = millis();
        analogWrite(BUZZER_PWM, 76);
        hasBuzzed = true;
    }
}

void resetBuzzer() {
    hasBuzzed = false;
    buzz_logged_time = 0;
    analogWrite(BUZZER_PWM, 0);
}

void controlBuzzer() {
    if ((PDU_CONTROL[0] & 0x02) != 0x00) {
        sendBuzzerPWR();
    } else {
        resetBuzzer();  // clear state when ECU deasserts the bit
    }
}

// #endif // BUZZER_H
