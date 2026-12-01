#include "smart_locker_system.h"

/**
* When A0 detects a voltage of about 0.3*Vcc, an interrupt will be generated
* waking the CPU from the sleep state. Because the voltage is generated from
* the keypad, whose buttons are debounce using software, the interrupt must
* implemented as a one shot to avoid repeated bounces and flag must be clear
* before being re-armed.
**/
ISR(PCINT1_vect) {
  //Oneshot interrupt
  PCMSK1 &= ~_BV(PCINT8); //Disable enable pin 23 (A0)
}

smart_locker smart_locker_construct() {
  smart_locker locker;

  locker.lockerState = LOCK;
  locker.previousState = LOCK;

  locker.isChangingPassword = 0;
  locker.passwordAttempts = 0;
  locker.userPassword = "";
  
  locker.sleepTimer = millis();
  locker.isInLockDown = false;
  
  locker.servoLock = servoConstruct();
  locker.keypad = keyPadConstruct();

  return locker;
}

void initSmartLocker() {
  /* Disable watchdog timer */
  MCUSR &= ~_BV(WDRF); //Clear WDFR before disabling the watchdog
  WDTCSR = _BV(WDCE) | _BV(WDE); //Configure watchdog enable (4 clock sequence)
  WDTCSR = 0; //Disable watchdog
  
  /* Partially arming the sleep state interrupt */
  noInterrupts();
  PCMSK1 = 0; //Disable all pins in pin change interrupt 1 (PCINT 14:8)
  PCIFR = _BV(PCIF1); //Clear pending interrupts from pin change interrupt 1 
  PCICR |= _BV(PCIE1); //Enable pin change interrupt 1 (PCINT 14:8)
  interrupts();

  /* Hardware components */
  initIndicators(); //Initialize indicators
  initKeyPad(); //Initialize Keypad
  initServo(); //Initialize Servo
}


uint8_t passwordAttempt(smart_locker* locker_p) {
  char tempChar = getKeyPadValue(&locker_p->keypad);
  static uint8_t newAttempt = true;

  if(newAttempt) { 
    Serial.print("Please input password: "); 
    newAttempt = false;
  }

  if(tempChar != '\0') { 
    locker_p->sleepTimer = millis(); //reset sleep timer
    //Do not play a sound for '#' (A different sound will be played)
    if(tempChar != '#') { 
      playBuzzer(&locker_p->buzzer, SOUND_BUTTON_PRESSED);
    } 
  } 

  if(tempChar == '*') {
    Serial.println("\nPassword cleared");
    locker_p->userPassword = "";
    newAttempt = true;
  }
  else if((tempChar != '\0') && (tempChar != '#')) {
    locker_p->userPassword += tempChar;
    Serial.print(tempChar);
  }
  else if (tempChar == '#') {
    if (locker_p->userPassword == "") { 
      Serial.println("\nInvalid Password"); 
      newAttempt = true;
    }
    else { 
      newAttempt = true;
      locker_p->passwordAttempts++;
      return comparePassword(locker_p); //Password is wiped in this function
    }
  }

  return false;
}

void changePassword(smart_locker* locker_p) {
  char tempChar = getKeyPadValue(&locker_p->keypad);
  static uint8_t changeAttempt = true;

  //message prompt
  if(changeAttempt) {
    Serial.print("Please input new password: ");
    changeAttempt = false;
  }

  if(tempChar != '\0') {
    locker_p->sleepTimer = millis(); //reset sleep timer
    //Do not play a sound for '#' (A different sound will be played)
    if(tempChar != '#') {
      playBuzzer(&locker_p->buzzer, SOUND_BUTTON_PRESSED);
    }
  } 

  //Cancel the password change
  if(tempChar == '*') {
    Serial.println("\nPassword change canceled");
    locker_p->isChangingPassword = false;
    locker_p->userPassword = "";
    changeAttempt = true;
  }
  //Append the user inputted password with character from the keypad
  else if((tempChar != '\0') && (tempChar != '#')) {
    Serial.print(tempChar);
    locker_p->userPassword += tempChar;
  }
  //If the string is not empty and '#' was pressed, attempt to
  //write their password to console.
  else if(tempChar == '#') {
    if(locker_p->userPassword == "") {
      Serial.println("\nInvalid password, no action peformed.");
      Serial.println("Please retry or cancel with *");
      changeAttempt = true;
    }
    else {
      locker_p->isChangingPassword = false;
      writePassword(locker_p); //Password is clear within the function attempt to write
      changeAttempt = true;
    }
  }
}

uint8_t comparePassword(smart_locker* locker_p) { 
  String hashPassword = hashBrown(locker_p->userPassword + salt_fetchSalt());
  locker_p->userPassword = ""; //Clear
  uint8_t isCorrect = 1; //Assume the password is correct
  uint8_t tempChar = '\0';
  
  //Out of bounds, assume the password is incorrect
  //THIS CODE EXIST IF OUTSIDE CONDITIONS IN THE PROGRAM CHANGE
  if(EEPROM_read(NULL, PASSWORD_LOCATION + PASSWORD_LENGTH) == EEPROM_INVALID_ADDRESS) {
    Serial.println("\nOut of bound: Password is too large");
    return 0;
  }

  //The current hash algorithm give back a 64 character string
  for(int i = 0; i < PASSWORD_LENGTH; i++) {
    EEPROM_read(&tempChar, PASSWORD_LOCATION + i);
    if(tempChar != hashPassword[i]) { isCorrect = 0; }
  }

  return isCorrect;
}

uint8_t writePassword(smart_locker* locker_p) {
  //Hash the password with the new salt
  String salt = salt_generateSalt();
  String hashPassword = hashBrown((locker_p->userPassword + salt));

  locker_p->userPassword = ""; //Clear
  uint8_t status = EEPROM_SUCCESSFUL;

  //Check for out of bound access
  status = EEPROM_read(NULL, PASSWORD_LOCATION + PASSWORD_LENGTH);
  if(status == EEPROM_INVALID_ADDRESS) {
    Serial.println("\nOut of bound: Password is too large");
    return EEPROM_INVALID_ADDRESS;
  }

  status = EEPROM_update_array((uint8_t*)hashPassword.c_str(), PASSWORD_LENGTH, PASSWORD_LOCATION);

  //Retry writing password
  if(status == EEPROM_FAILED_TO_WRITE) {
    status = EEPROM_update_array((uint8_t*)hashPassword.c_str(), PASSWORD_LENGTH, PASSWORD_LOCATION);

    if(status = EEPROM_FAILED_TO_WRITE) {
      Serial.println("\nFail to write: Unable to write password to EEPROM");
    }
  }

  //Store the salt in EEPROM and indicate that the password was successfully written
  if(status == EEPROM_SUCCESSFUL) { 
    Serial.println("\nNew Password set!"); 
    salt_storeSalt(salt);
  }

  return status;
}

void sleepRoutine(smart_locker* locker) {
  /* Announce that it's sleeping and flush the serial monitor */
  Serial.println("\nSleeping");
  Serial.flush(); //Needed to print to console without unndefined behavior
  
  /* Clear relevant variable like the password and indicators*/
  locker->passwordAttempts = 0;
  locker->userPassword = "";

  turnOffIndicators(&locker->buzzer); //Turns of the buzzer and leds

  /* Prepare registers for shutdown (enable certain interrrupts) */
  ADCSRA &= ~_BV(ADEN); //Disables the ADC (has to be disable before shutdown)
  PRR |= _BV(PRADC); //Turn off the ADC 
  
  /* Shutdown */
  noInterrupts();
  PCIFR = _BV(PCIF1); //Clear pending interrupt from pin change interrupt 1
  PCMSK1 |= _BV(PCINT8); //Enable pin 23 (A0) as pin change interrupt

  SMCR = _BV(SM1) | _BV(SE); //enable sleep mode -> power down

  MCUCR |= _BV(BODSE) | _BV(BODS); //Enable the change to the brown-out decector
  MCUCR &= _BV(BODSE) | _BV(BODS) & ~_BV(BODSE); //Disable the BOD
  interrupts(); //Sets the interrupt bit (I) in SREG (marco for SEI()).
  asm volatile("sleep"); //Shut down 
  
  /* Wake up set up */
  SMCR = 0; //Disable sleep mode

  //For this project, the pin change interrupts are disabled in the
  //ISR(PCINT1_vect), acting as a sort of one-shot interrupt to get
  //around the button bouncing, which is software controlled. Hence, 
  //the interrupt flag clear before enabling the pin change interrupt 1.

  PRR &= ~_BV(PRADC); //Turn on ADC
  ADCSRA |= _BV(ADEN); //Enable ADC

  locker->sleepTimer = millis(); //Reset the sleep timer
  Serial.println("Waking");
  
  toggleLEDs(RED_LED);

  //Quick fix to the passwordAttempt function (Assume the attempt variable remain false upon shutdown)
  if(locker->lockerState == LOCK) { Serial.print("Please input new password: "); }
}

bool sleepCheck(smart_locker* locker_p) {
  if((millis() - locker_p->sleepTimer) > TIME_UNTIL_SLEEP) { return true; }
  else { return false; }
}

void lockdown(smart_locker* locker_p) {
  static bool buzzerFlip = true;
  static uint64_t delay = 0;

  Buzzer* buzzer = &locker_p->buzzer;

  //One condition will be turned false in the if statement
  if(!buzzer->isActive && (millis() - delay > BUZZER_DURATION_LOCKDOWN)) {
    if(buzzerFlip) { playBuzzer(buzzer, SOUND_LOCKDOWN); }
    else { delay = millis(); }
    buzzerFlip = !buzzerFlip;
  }

  if(locker_p->sleepTimer + TIME_TO_EXIT_LOCKDOWN < millis()) {
    locker_p->sleepTimer = millis(); //Prevent the device from falling asleep
    locker_p->isInLockDown = false;
    playBuzzer(buzzer, SOUND_OFF);
    buzzerFlip = true;
  }
}

void servoStateTranslation(smart_locker* locker_p) {
  Servo* servo_p = &locker_p->servoLock;
 _STATE state = TRANSISTION;

  if(servo_p->force_stop == true) { state = locker_p->previousState; } //If the servo fails to lock/open, assume previous state;
  else if(servo_p->position == servo_is_close) { state = LOCK; } //The servo is close, thus the locker is closed
  else if(servo_p->position == servo_is_open) { state = OPEN; } //The servo is open, thus the locker is open
  locker_p->lockerState = state;

  if(state == LOCK) { toggleLEDs(RED_LED); } // Close LED
  else { toggleLEDs(GREEN_LED); } // Open LED

  playBuzzer(&locker_p->buzzer, SOUND_MOTOR_FINISHED); //Signal the LED is finished
}

void openLocker(smart_locker* locker_p) {
  locker_p->previousState = LOCK;
  locker_p->lockerState = TRANSISTION;
  turnServo(&locker_p->servoLock, servo_is_open);
  toggleLEDs(YELLOW_LED); //Transistion LED
}

void closeLocker(smart_locker* locker_p) {
  locker_p->previousState = OPEN;
  locker_p->lockerState = TRANSISTION;
  turnServo(&locker_p->servoLock, servo_is_close);
  toggleLEDs(YELLOW_LED); //Transistion LED
}
