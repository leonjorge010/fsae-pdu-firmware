/*
    node2.ino
    @author Jacob Santos, Christian Kuklis
    California Baptist University
    Electronics Subsystem, Lancers Electric Racing
*/

#include "pins.h"
#include "canbus.h"
#include "buzzer.h"
#include "brake.h"
#include "fan.h"
#include "bspd.h" 
#include "drs.h" //added
#include "lvsensor.h" //added
#include <Servo.h>

// global servo instance used by DRS code
Servo servo;

void printDebugVar(String text, double num);
void printFrame();

void setup() {
    setupCAN();
    setupPinModes();
    setupFans();
    servo.attach(DRS_PWM);
}

void loop() {
    //recieve canbus messages
    ReceiveMultipleMessages();

    //control accessories
    controlBuzzer();
    controlBrake();
    controlFans();
    setDRSAngle();
    
    //check faults
    read_LV_Voltage();
    checkBSPDFault();
    
    //send canbus messages
    sendCANMessage();

    //debug canbus
    printFrame();
}

/*--------|Methods|--------*/

void printDebug(int apps_pwm_can, int brake_val_can, int r2d_status_can, bool button_status, bool inverter_status) {
    printDebugVar("apps_pwm_can: ", apps_pwm_can);
    printDebugVar("brake_val_can: ", brake_val_can);
    printDebugVar("r2d_status_can: ", r2d_status_can);
    printDebugVar("button_status: ", button_status);
    printDebugVar("inverter_status: ", inverter_status);
    // printDebugVar("some_pin: ", analogRead(A5) * 255.0 / 1023.0);
    Serial.println();
}

void printDebugVar(String text, double num) {
    Serial.print(text + num + "\t");
}

void printFrame() {
    Serial.println("__________CAN FRAMES__________");
    Serial.println("PDU_CONTROL (ECU->PDU):");
    for (uint8_t i = 0; i < 8; i++) {
        Serial.print(PDU_CONTROL[i]);
        Serial.print(" ");
    }
    Serial.println();
    Serial.println("PDU_DATA (PDU->ECU):");
    for (uint8_t i = 0; i < 8; i++) {
        Serial.print(PDU_DATA[i]);
        Serial.print(" ");
    }
    Serial.println();
    Serial.println("______________________________");
}
