#include "smart_locker_system.h"

void smartLockerFSM(smart_locker* locker_p);

void setup() {
  // put your setup code here, to run once:
  Serial.begin(9600);
  initSmartLocker();
}

void loop() {
  // put your main code here, to run repeatedly:
  smart_locker locker; //Create smart locker system
  locker = smart_locker_construct();
  closeLocker(&locker); //Close upon start up

  while(1) {
    smartLockerFSM(&locker);
    checkBuzzerOffCondition(&locker.buzzer);
    checkBattery();
  }
}

void smartLockerFSM(smart_locker* locker_p) {
  uint8_t attemptTracker = locker_p->passwordAttempts;
  static uint8_t firstSleepFromOpenCall = true;
  static uint8_t passHold = false;
  static uint64_t hold_check = 0;
  uint8_t tempChar = '\0';
  
  switch (locker_p->lockerState) {
  case LOCK:
    if(locker_p->isInLockDown) { lockdown(locker_p); }
    else if(sleepCheck(locker_p)) { sleepRoutine(locker_p); }
    else if(passwordAttempt(locker_p)) {
      Serial.println("\nPassword Accepted!");
      locker_p->passwordAttempts = 0;

      playBuzzer(&locker_p->buzzer, SOUND_PASSWORD_ACCEPTED);
      openLocker(locker_p);
    }
    else if(locker_p->passwordAttempts > attemptTracker) {
      if(locker_p->passwordAttempts > MAX_ATTEMPTS) {
        playBuzzer(&locker_p->buzzer, SOUND_LOCKDOWN);
        Serial.println("\nEntering lockdown");
        locker_p->passwordAttempts = 0;
        locker_p->isInLockDown = true;
      }
      else {
        playBuzzer(&locker_p->buzzer, SOUND_PASSWORD_DENIED);
        Serial.println("\nWrong Password"); 
      }
    }
    break;
  case OPEN:
    tempChar = getKeyPadValue(&locker_p->keypad);

    if(firstSleepFromOpenCall && sleepCheck(locker_p)) {
      if(!servoForceStop(&locker_p->servoLock)) { closeLocker(locker_p); }
      else { 
        Serial.println("\nLocker is blocked, please remove the blockage");
        firstSleepFromOpenCall = false; 
      }
    }
    else if(tempChar == '#') { 
      locker_p->lockerState = CHANGE_PASSWORD;
      locker_p->sleepTimer = millis();
      hold_check = millis();
      playBuzzer(&locker_p->buzzer, SOUND_BUTTON_PRESSED);
    }
    else if(tempChar == '*') {
      locker_p->sleepTimer = millis();
      firstSleepFromOpenCall = true;
      playBuzzer(&locker_p->buzzer, SOUND_BUTTON_PRESSED);
      closeLocker(locker_p);
    }
    break;
  case CHANGE_PASSWORD:
    if(locker_p->isChangingPassword) {
      changePassword(locker_p); //Can clear 'isChangingPassword' bool
      if(!locker_p->isChangingPassword) {
        playBuzzer(&locker_p->buzzer, SOUND_PASSWORD_ACCEPTED);
        locker_p->lockerState = OPEN;
        toggleLEDs(GREEN_LED);
        passHold = false;
      }
    }
    else {
      tempChar = getKeyPadValue_unstable();

      if(!passHold && (millis() - hold_check > PASSWORD_CHANGE_HOLD_TIME)) {
        playBuzzer(&locker_p->buzzer, SOUND_PASSWORD_ACCEPTED);
        toggleLEDs(YELLOW_LED);
        passHold = true;
      }

      //Released
      if(tempChar != '#') { 
        if(passHold) { locker_p->isChangingPassword = true; }
        else { locker_p->lockerState = OPEN; }  
      }
    }
    break;
  case TRANSISTION:
    servoBlockageCheck(&locker_p->servoLock);
    if(servoIsIdle(&locker_p->servoLock)) { servoStateTranslation(locker_p); }
    break;
  }
}
