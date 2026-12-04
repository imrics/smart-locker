#ifndef SMART_LOCKER_V2
#define SMART_LOCKER_V2

#include "EEPROM_lib.h"
#include "hashbrown.h"
#include "salt.h"

#include "keypad.h"
#include "servo_controller.h"

#include "indicators.h"

#define PASSWORD_LOCATION 0
#define TIME_UNTIL_SLEEP 30000
#define TIME_TO_EXIT_LOCKDOWN 20000
#define PASSWORD_CHANGE_HOLD_TIME 2000

#define PASSWORD_LENGTH 64 //This is the current set length of the password
#define MAX_ATTEMPTS 5

typedef enum _STATE {
  LOCK, OPEN, CHANGE_PASSWORD, TRANSISTION
};

typedef struct _SMART_LOCKER {
  /* State of the locker */
  _STATE lockerState;
  _STATE previousState;

  /* Password tracking */
  uint8_t isChangingPassword;
  uint8_t passwordAttempts;
  String userPassword;

  uint64_t sleepTimer;
  bool isInLockDown;

  /* Components */
  Keypad keypad;
  Servo servoLock;
  Buzzer buzzer;
} smart_locker;

smart_locker smart_locker_construct();
void initSmartLocker();

/* Password Functions */
uint8_t passwordAttempt(smart_locker* locker_p);
void changePassword(smart_locker* locker_p);

uint8_t comparePassword(smart_locker* locker_p);
uint8_t writePassword(smart_locker* locker_p);

/* Sleep Controls */
void sleepRoutine(smart_locker* locker);
bool sleepCheck(smart_locker* locker_p);

/* LockDown Controls */
void lockdown(smart_locker* locker_p);

/* Servo to Locker Translation */
void servoStateTranslation(smart_locker* locker_p);
void openLocker(smart_locker* locker_p);
void closeLocker(smart_locker* locker_p);

#endif
