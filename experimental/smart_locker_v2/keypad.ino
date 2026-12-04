#include "keypad.h"

/**
* Return a construct of the keypad with its default values
* @return: keypad default construct of the Keypad struct.
**/
Keypad keyPadConstruct() {
  Keypad keypad;

  keypad.lastDetectedPress = millis();
  keypad.buttonIsPressed = false;
  keypad.holdLock = false;
  return keypad;
}

/**
* Initializes the pin related with the keypad
**/
void initKeyPad() {
  pinMode(KEYPAD_READ_PIN, INPUT);
}

/**
* Convert the voltage signal read by the ADC pin for the servo
* into its corresponding character as seen on the keypad
* @param ADC_val: an ADC value created by the ADC module of the ATmega
* @return: keypad character or null if no voltage is read
**/
char keyToChar(uint16_t ADC_val) {
  //Because the values that could come from ADC are variable because of external
  //conditions (EX. resistor tolarance),
  //it best to use a series of if else statements

  //Tolerance range from +-10, to simplify the code, the value are arrange
  //in descending order. So now the tolerance only subtracts 10.

  uint16_t tol = 10; //Tolerance
  
  //If the button is not pressed then it likely in these ranges
  if ( (ADC_val <= 450) || (ADC_val >= 900) ) { return '\0'; } //early skip
  else if ( ADC_val >= (823 - tol) ) { return '1'; }  // 1
  else if ( ADC_val >= (784 - tol) ) { return '4'; }  // 4
  else if ( ADC_val >= (749 - tol) ) { return '7'; }  // 7
  else if ( ADC_val >= (717 - tol) ) { return '*'; }  // *
  else if ( ADC_val >= (688 - tol) ) { return '2'; }  // 2
  else if ( ADC_val >= (661 - tol) ) { return '5'; }  // 5
  else if ( ADC_val >= (636 - tol) ) { return '8'; }  // 8
  else if ( ADC_val >= (612 - tol) ) { return '0'; }  // 0
  else if ( ADC_val >= (591 - tol) ) { return '3'; }  // 3
  else if ( ADC_val >= (571 - tol) ) { return '6'; }  // 6
  else if ( ADC_val >= (552 - tol) ) { return '9'; }  // 9
  else if ( ADC_val >= (534 - tol) ) { return '#'; }  // #
  else { return '\0'; } // In case value was indeterimant
}

/**
* Implements deboucing logic to the keypad button, additionally, will refuse a
* repeated input if the button remains pressed. This function is the primary means
* of obtaining the key pressed on the keypad for this project.
* @return: Return a character associated with the key pressed
**/
char getKeyPadValue(Keypad* keypad_p) {
  uint16_t ADC_val = analogRead(KEYPAD_READ_PIN);

  //boolean for conditional readability
  bool debounceElapse = (millis() - keypad_p->lastDetectedPress) > DEBOUNCE_TIME;

  if(!keypad_p->buttonIsPressed && (ADC_val > PRESSED_VOLTAGE_THRESHOLD)) {
    keypad_p->lastDetectedPress = millis();
    keypad_p->buttonIsPressed = true;
  }
  else if(keypad_p->buttonIsPressed && debounceElapse) {
    if(ADC_val < PRESSED_VOLTAGE_THRESHOLD) {
      //FUTURE NOTE-TO-SELF: Debouncing is already handle naturually by this
      //function for releasing, so stop rechecking the logic. (TIMES CHECKED: 7)
      keypad_p->buttonIsPressed = false;
      keypad_p->holdLock = false;
    }
    //Do not accept another key until the button is released and pressed again
    else if(!keypad_p->holdLock) {
      keypad_p->lastDetectedPress = millis();
      keypad_p->holdLock = true;
      return keyToChar(ADC_val);
    }
  }

  return '\0';
}

/**
* An ustable variant getKeyPadValue, lacking both debouncing and
* check if the button is held. Without either, the function is prone
* to error, unless the button is already held and debounce before
* calling this function.
* @param keypad_p: pointer to keypad struct
* @return: return immediate press character
**/
char getKeyPadValue_unstable() {
  return keyToChar(analogRead(KEYPAD_READ_PIN));
}
