#include "servo_controller.h"

Servo servoConstruct() {
  Servo servo;

  servo.force_stop = false;
  servo.isIdle = true;

  servo.lastCurrentPoll = millis();
  servo.transistionTime = millis();

  servo.overCurrentCount = 0;
  servo.position = servo_is_close;
  servo.switchCount = 0;

  return servo;
}

void initServo() {
  pinMode(SERVO_CURRENT_PROBE, INPUT);
  pinMode(SERVO_POWER_PIN, OUTPUT);
  pinMode(SERVO_PULSE_PIN, OUTPUT);
  servoPulseSetup();
}

void servoPulseSetup() {
  //Clear Timer1 control registers
  TCCR1A = 0;
  TCCR1B = 0;

  TCNT1 = 0; //Initializes counter value to 0
  ICR1 = 20000; //Frequency 50 Hz
}

void servoPulseOn() {
  digitalWrite(SERVO_POWER_PIN, HIGH); //give the servo power (power ON)
  TCCR1A = _BV(COM1A1);
  TCCR1B = _BV(WGM13) | _BV(CS11);
}

void servoPulseOff() {
  noInterrupts();
  while (PINB & _BV(PB1)); // Finish the Servo pulse before stopping Timer1.
  TCCR1A &= ~_BV(COM1A1);
  TCCR1B &= ~_BV(CS11);
  interrupts();
  digitalWrite(SERVO_POWER_PIN, LOW); //Cut Servo power (power OFF)
}

void turnServo(Servo* servo_p, servo_position to_position) {
  bool toOpen = (to_position == servo_is_open);

  OCR1A = (toOpen ? SERVO_OPEN_PULSE : SERVO_CLOSE_PULSE);
  servo_p->position = (toOpen ? servo_is_open : servo_is_close);
  Serial.println(toOpen ? ("Unlocking") : ("Locking"));

  servo_p->overCurrentCount = 0; //Reset the over current count
  servo_p->isIdle = false;

  servoPulseOn(); //Turn on the servo pulse

  //Record when the transistion happend and renew sample time
  servo_p->transistionTime = millis();
  servo_p->lastCurrentPoll = millis();
}

void pollServoCurrent(Servo *servo_p) {
  uint16_t overCurrentThreshold;

  //At the beginning of being turn on, there is typically a huge spike
  //in voltage. So the is some time is required before accurate polling
  //can be taken. TLDR: Skip sampling current for a short period.
  bool deadTimeActive = millis() - servo_p->transistionTime < SERVO_DEAD_TIME_PERIOD;
  bool canSample = millis() - servo_p->lastCurrentPoll > SERVO_SAMPLE_PERIOD;

  if(canSample && !deadTimeActive) {
    servo_p->lastCurrentPoll = millis(); //Update poll time

    if(servo_p->position == servo_is_close) { overCurrentThreshold = MAX_CURRENT_CLOSING; } //Open to Close (is_close means it moving to close in this context)
    else { overCurrentThreshold = MAX_CURRENT_OPENING; } //Close to Open (is_open means it moving to open in this context)

    if(analogRead(SERVO_CURRENT_PROBE) > overCurrentThreshold) { servo_p->overCurrentCount++; }
    else { servo_p->overCurrentCount = 0; } //Reset count, assuming a random voltage spike
  }
}

void servoBlockageCheck(Servo *servo_p) {
  bool isFinishTurning = millis() - servo_p->transistionTime > SERVO_FINISH_TIME;
  pollServoCurrent(servo_p);

  if(servo_p->overCurrentCount > MAX_SPIKE_COUNT) {
    servo_p->switchCount++;

    //If servo exceeds the max reverse attempts, its considered to be under total blockage
    if(servo_p->switchCount > MAX_REVERSE_ATTEMPTS) {
      servoPulseOff(); //Cut power and pulse
      servo_p->overCurrentCount = 0;
      servo_p->switchCount = 0;

      servo_p->force_stop = true;
      servo_p->isIdle = true;
    }
    else {
      //Reverse servo direction
      if(servo_p->position == servo_is_open) { turnServo(servo_p, servo_is_close); }
      else { turnServo(servo_p, servo_is_open); }
    }
  }
  else if (isFinishTurning) {
    servo_p->overCurrentCount = 0;
    servo_p->switchCount = 0;

    servo_p->force_stop = false;
    servo_p->isIdle = true;
    servoPulseOff();
  }
}

bool servoIsIdle(Servo* servo_p) {
  return servo_p->isIdle;
}

bool servoForceStop(Servo* servo_p) {
  return servo_p->force_stop;
}
