include <Servo.h>

extern Servo servo;

const int ANGLE_ON = 30;
const int ANGLE_OFF = 0;

//make an if statement with ANGLE_ON and ANGLE_OFF to set DRS power

void setDRSAngle() {
    int percentPower;
    if ((PDU_CONTROL[0] & 0x08) != 0x00) {
        // DRS is active, set power based on percentage
        // assume 30% when on for now, can adjust later based on testing
        percentPower = ANGLE_ON; // Set to 30% when DRS is active
    } else {
        // DRS is inactive, set power to 0
        percentPower = ANGLE_OFF;
    }
    //EDIT MORE HERE-----------------------------------------------------------------------------------FIXMEFIXMEFIXME
    
    percentPower = constrain(percentPower, 0, 100); // Ensure power is between 0 and 100%
    int pwmValue = map(percentPower, 0, 100, 0, 180); // Map to PWM range
    servo.write(pwmValue);
    
}

//NOTE: bitmask needed
