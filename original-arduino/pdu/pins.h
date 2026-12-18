// #ifndef PINS_H
// #define PINS_H



// GPIO analog and digital pins
enum PINS {
    CAN_INT             = 2,
    CAN_CS              = 53,

    BATTERY_FAN_RELAY      = 20,
    COOLING_RELAY       = 21,

    BRAKE_LIGHT_PWM     = 8,
    BUZZER_PWM          = 7,

    //MUST ADD DRS PIN

    DRS_PWM              = 12,

    //add I2C pins for current sensor

    BSPD_FAULT_PIN      = 29, //spliced into PCB, needs to be added to PCB design (will A0 be good?)
    LV_SENSOR_PIN        = A0, //analog pin for LV voltage sensor, also needs to be added to PCB design 
    //LVsensor pin? analog
};

void setupPinModes() {
    
    //set digital output pins
    pinMode(BRAKE_LIGHT_PWM, OUTPUT);
    pinMode(BUZZER_PWM, OUTPUT);
    pinMode(DRS_PWM, OUTPUT);

    pinMode(BATTERY_FAN_RELAY, OUTPUT);
    pinMode(COOLING_RELAY, OUTPUT);

    //set digital input pins
    pinMode(BSPD_FAULT_PIN, INPUT);

    //set I2C pins
}

// #endif // PINS_H
