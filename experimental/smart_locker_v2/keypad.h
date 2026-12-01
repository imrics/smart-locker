#ifndef KEYPAD_H
#define KEYPAD_H

#define KEYPAD_READ_PIN A0 //Analog read input to gathered
#define DEBOUNCE_TIME 30 //estimated time it takes to stop bouncing in milliseconds
#define PRESSED_VOLTAGE_THRESHOLD 10 //Approximately indicating a button has been pressed

typedef struct _Keypad {
  uint64_t lastDetectedPress; //Updating this value does not mean the key press was registed
  bool buttonIsPressed; //Indicates the button pressed has been aknowledge but NOT updated yet
  bool holdLock; //Prevents repeated input of the same key
} Keypad;

Keypad keyPadConstruct();
void initKeyPad();

char keyToChar(uint16_t ADC_val);
char getKeyPadValue(Keypad* keypad_p);
char getKeyPadValue_unstable();

#endif
