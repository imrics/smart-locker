#include "EEPROM_lib.h"
#include "hashbrown.h"
#include "salt.h"
#include "Indicators.h"

const int adc_pin = A0;
const int current_pin = A1;
const int unlock_trip = 32;
const int lock_trip = 40;

// state variables
State state = LOCKING;
//String valid_password = "03AC674216F3E15C761EE1A5E255F067953623C8B388B4459E13F978D7C846F4";
//Hash of "1234 with assumption of a initial salt of 16 NULLs"
//String valid_password = "26EC09ABDE52FB0D39C9E0649E7FD74940A13EBADB4956B5C43AF59176398479";
//Hash seen by the stand atmega328p, why it differ is currently unknown
String valid_password = "7424B80BD5B81DF2034C9F21A74FD22D82E4DBC286A2130E5B6959E0C87479FE";
String entered_password = "";

// keypad state variables
enum KeyState { WAIT_FOR_RELEASE, READY, PRESSED };
KeyState key_state = WAIT_FOR_RELEASE;
char pressed_key = '\0';
uint32_t key_started = 0;

// timing vars
uint32_t move_started = 0;
uint32_t last_poll = 0;
byte spike_count = 0;
uint32_t last_activity = 0;

ISR(WDT_vect) {} // The watchdog only wakes the CPU; it does not reset it.

bool isIdle(uint32_t now) {
  return (state == LOCKED || state == UNLOCKED) && key_state == READY &&
         entered_password == "" &&
         (uint32_t)(now - last_activity) >= 30000;
}

bool shouldSleep(uint32_t now) {
  return isIdle(now) && !feedbackActive();
}

void powerDown() {
  ADCSRA &= ~_BV(ADEN);
  noInterrupts();
  __asm__ __volatile__("wdr" ::: "memory");
  MCUSR &= ~_BV(WDRF);
  WDTCSR = _BV(WDCE) | _BV(WDE);
  WDTCSR = _BV(WDIF) | _BV(WDIE) | _BV(WDP0); // Approximately 32 ms.
  SMCR = _BV(SM1) | _BV(SE);
  // Keep interrupt enable and sleep adjacent so a wakeup cannot be missed.
  __asm__ __volatile__("sei\n\tsleep\n\tcli" ::: "memory");
  SMCR = 0;
  WDTCSR = _BV(WDCE) | _BV(WDE);
  WDTCSR = 0;
  ADCSRA |= _BV(ADEN);
  interrupts();
}

char voltageToKey(float voltage) {
  if (voltage > 3.8500 || voltage < 2.1500) {
    return '\0';
  }
  else if (voltage >= 3.6397) return '1';
  else if (voltage >= 3.4314) return '4';
  else if (voltage >= 3.2456) return '7';
  else if (voltage >= 3.0790) return '*';
  else if (voltage >= 2.9286) return '2';
  else if (voltage >= 2.7922) return '5';
  else if (voltage >= 2.6680) return '8';
  else if (voltage >= 2.5544) return '0';
  else if (voltage >= 2.4500) return '3';
  else if (voltage >= 2.3539) return '6';
  else if (voltage >= 2.2650) return '9';
  else return '#';
}

bool motorMoving() {
  return state == LOCKING || state == UNLOCKING;
}

void startMove(State destination) {
  state = destination;
  move_started = last_poll = millis();
  spike_count = 0;
  entered_password = "";
  key_state = WAIT_FOR_RELEASE;

  bool locking = state == LOCKING;
  OCR1A = locking ? 1000 : 2000;
  TCCR1A |= _BV(COM1A1);
  TCCR1B |= _BV(CS11);
  Serial.println(locking ? F("Locking") : F("Unlocking"));
}

void reverseMotor() {
  Serial.println(F("Blocked: returning to previous position"));
  startMove(state == UNLOCKING ? LOCKING : UNLOCKING);
}

void updateMotor(uint32_t now) {
  if (!motorMoving()) return;
  uint32_t sample_elapsed = now - last_poll;
  uint32_t elapsed = now - move_started;
  if (elapsed >= 450) {
    reverseMotor();
    return;
  }
  if (sample_elapsed < 20) return;
  last_poll = now;
  
  analogRead(current_pin);
  int current = analogRead(current_pin);

  bool locking = state == LOCKING;
  int threshold = locking ? lock_trip : unlock_trip;
  if (elapsed > (locking ? 250 : 200) && current >= threshold) spike_count++;
  else spike_count = 0;

  if (spike_count >= 3) {
    reverseMotor();
  } else if (elapsed >= 400 && spike_count == 0) {
    while (PINB & _BV(PB1)) {} // Finish the D9 pulse before stopping Timer1.
    TCCR1A &= ~_BV(COM1A1);
    TCCR1B &= ~_BV(CS11);
    digitalWrite(9, LOW);
    state = locking ? LOCKED : UNLOCKED;
    last_activity = now;
    Serial.println(locking ? F("Locked") : F("Unlocked"));
  }
}

void handleKey(char key) {
  String salt;

  if (state == CHANGING_PASSWORD) {
    if (key == '*') {
      entered_password = "";
      state = UNLOCKED;
      showFeedback(UI_CANCEL);
      Serial.println("Password change canceled");
    } else if (key == '#') {
      if (entered_password != "") {
        salt = salt_generateSalt(); //Generated a salt for the password
        for(int i = 0; i < SALT_SIZE; i++) { entered_password += salt[i]; } //For require, otherwise error will occur with '+='
        String hashed_password = hashBrown(entered_password); //Hash the password
        if (EEPROM_update_array((uint8_t *)hashed_password.c_str(),
                                hashed_password.length() + 1, 0) != EEPROM_SUCCESSFUL) {
          entered_password = "";
          Serial.println("Password save failed");
          showFeedback(UI_ERROR);
        } else {
          salt_storeSalt(salt); //If the new password is allocated, update the salt
          valid_password = hashed_password;
          entered_password = "";
          state = UNLOCKED;
          showFeedback(UI_SUCCESS);
          Serial.println("Password changed");
        }
      } else {
        Serial.println("Enter a password first");
        showFeedback(UI_ERROR);
      }
    } else {
      entered_password += key;
    }
  } else if (key == '*') {
    entered_password = "";
    if (state == UNLOCKED) startMove(LOCKING);
  } else if (state == LOCKED && key == '#') {
    salt = salt_fetchSalt();
    for(int i = 0; i < SALT_SIZE; i++) { entered_password += salt[i]; }
    if (hashBrown(entered_password) == valid_password) startMove(UNLOCKING);
    else {
      Serial.println("Incorrect password");
      showFeedback(UI_ERROR);
    }
    entered_password = "";
  } else if (state == LOCKED) {
    entered_password += key;
  }
}

void updateKeypad(uint32_t now) {
  if (!shouldSleep(now) && (uint32_t)(now - last_poll) < 20) return;
  if (shouldSleep(now) && (uint32_t)(last_poll - last_activity) < 30000) {
    Serial.println(F("Power down"));
    Serial.flush();
  }
  last_poll = now;
  analogRead(adc_pin); // Discard after switching from A1.
  char key = voltageToKey(analogRead(adc_pin) * (5.0 / 1023.0));
  if (key != '\0') {
    if (shouldSleep(now)) {
      Serial.println(F("Awake"));
      wakeBattery();
      digitalWrite(4, HIGH);
    }
    last_activity = now;
  }

  switch (key_state) {
    case WAIT_FOR_RELEASE:
      if (key == '\0') key_state = READY;
      break;
    case READY:
      if (key != '\0') {
        pressed_key = key;
        key_started = now;
        key_state = PRESSED;
      }
      break;
    case PRESSED:
      if (key == '\0') {
        key_state = READY;
        Serial.println(pressed_key);
        handleKey(pressed_key);
      } else if (key == '#' && pressed_key == '#' && state == UNLOCKED &&
                 (uint32_t)(now - key_started) >= 5000) {
        state = CHANGING_PASSWORD;
        entered_password = "";
        key_state = WAIT_FOR_RELEASE;
        showFeedback(UI_NOTICE);
        Serial.println("Enter new password, then press #");
      }
      break;
  }
}

void setup() {
  // put your setup code here, to run once:
  Serial.begin(9600); 

  // read saved digits from EEPROM
  /* NOTE: THIS WORKS UNDER THE ASSUMPTION THAT PASSWORD IS ALREADY THERE OR ALL EEPROM CELL ARE CLEAR (0 = '\0') */
  String saved_password = "";
  for (uint16_t address = 0; address <= EEPROM_SIZE; address++) {
    uint8_t digit;
    EEPROM_read(&digit, address);

    if (digit == '\0') {
      if (saved_password != "") valid_password = saved_password;
      break;
    }

    if (!isHexadecimalDigit(digit)) break;
    saved_password += char(digit);
  }
  pinMode(4, OUTPUT);
  setupIndicators();
  pinMode(adc_pin, INPUT);
  pinMode(current_pin, INPUT);
  setupBattery();
  pinMode(9, OUTPUT);
  digitalWrite(4, HIGH);
  // clear Timer1 control registers
  TCCR1A = 0;
  TCCR1B = 0;

  TCNT1 = 0; // initializes counter value to 0
  ICR1 = 20000; // frequency 50 Hz
  OCR1A = 1000; // locked position 1 ms pulse width

  // Timer1 sends PWM on pin 9
  TCCR1A = _BV(COM1A1);
  TCCR1B = _BV(WGM13) | _BV(CS11);
  startMove(LOCKING);
}

void loop() {
  uint32_t now = millis();
  State previous_motor_state = state;
  updateMotor(now);
  updateMotorFeedback(previous_motor_state, state);
  if (state == LOCKED || state == UNLOCKED || state == CHANGING_PASSWORD) {
    updateKeypad(now);
  }
  now = millis(); // Battery/EEPROM/Serial work may cross the idle-sleep deadline.
  pauseBatteryWarning();
  updateIndicators(now, state, isIdle(now));
  if (shouldSleep(now)) {
    digitalWrite(4, LOW);
    powerDown();
  }
}
