#ifndef SERVO_CONTROLLER_H
#define SERVO_CONTROLLER_H

/* Pins */
#define SERVO_CURRENT_PROBE A1
#define SERVO_PULSE_PIN 9 //PWM pin connect to Timer 1 (digital pin 9)
#define SERVO_POWER_PIN 4

/* Timing */
#define SERVO_OPEN_PULSE 2000
#define SERVO_CLOSE_PULSE 1000
#define SERVO_TURNING_TIME 400 //milliseconds

/* Sampling */
#define SERVO_FINISH_TIME 400 //milliseconds
#define SERVO_SAMPLE_PERIOD 20 //milliseconds
#define SERVO_DEAD_TIME_PERIOD 200 //milliseconds
#define MAX_SPIKE_COUNT 3
#define MAX_REVERSE_ATTEMPTS 3

#define MAX_CURRENT_CLOSING 32
#define MAX_CURRENT_OPENING 40

//Servo state (turnServo() ultilize it has change of position)
typedef enum servo_position {
  servo_is_open,
  servo_is_close
};

typedef struct _Servo {
  uint8_t overCurrentCount; //Counts the amount of polls the servo exceed it curent limit
  uint8_t switchCount; //Counts the amount time its force to switch
  bool force_stop; //The servo is facing total blockage from all directions
  bool isIdle; //The servo is not current moving to a different position, rather its idle

  uint64_t transistionTime; //Tracks the time the servo has been moving
  uint64_t lastCurrentPoll; //Track the current draw of the current

  servo_position position; //Servo position
} Servo;

/* Functions */
Servo servoConstruct();

void initServo();
void servoPulseSetup();

void servoPulseOn();
void servoPulseOff();

void turnServo(Servo* servo_p, servo_position to_position);
void pollServoCurrent(Servo* servo_p);
void servoBlockageCheck(Servo* servo_p);

bool servoIsIdle(Servo* servo_p);
bool servoForceStop(Servo* servo_p);

#endif
