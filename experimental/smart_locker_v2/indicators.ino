#include "indicators.h"

/**
* initialized the buzzer struct variables.
* @return A buzzer struct with all variable initialized
**/
Buzzer buzzerConstruct() {
  Buzzer buzzer;

  buzzer.cutOff_time = 0;
  buzzer.time_duration = 0;
  buzzer.isActive = false;
  buzzer.lastFreq = SOUND_OFF;

  return buzzer;
}

/**
* Setups the pins used by the LEDs, buzzer pin, associated timer for the buzzer (Timer 2)
* with the appropriate I/O modes. Additionally, the pin are set to their default state upon,
* start-up. 
**/
void initIndicators() {
  /* Battery indicator */
  pinMode(BATTERY_VOLTAGE_PIN, INPUT);
  pinMode(LOW_BATTERY_LED, OUTPUT);
  digitalWrite(LOW_BATTERY_LED, LOW);

  /* LED indicators */
  pinMode(YELLOW_LED_PIN, OUTPUT);
  pinMode(GREEN_LED_PIN, OUTPUT);
  pinMode(RED_LED_PIN, OUTPUT);

  digitalWrite(YELLOW_LED_PIN, LOW);
  digitalWrite(GREEN_LED_PIN, LOW);
  digitalWrite(RED_LED_PIN, LOW);

  /* Buzzer indicator */
  pinMode(BUZZER_PIN, OUTPUT);

  TIMSK2 = 0; //Disable interrupts on timer 2
  TCCR2A = 0; //Clear timer 2 control A register
  TCCR2B = 0; //Clear timer 2 control B register
}

/**
* Turn off all indicators, including turning off and disconnecting the buzzer
* from the buzzer pin.
* @param buzzer: pointer to buzzer a buzzer struct
**/
void turnOffIndicators(Buzzer* buzzer) {
  toggleLEDs(LED_OFF); //Turn off all LEDs
  playBuzzer(buzzer, SOUND_OFF); //Turn off the buzzer timer
  digitlWrite(LOW_BATTERY_LED, LOW); //Turn of the Low Battery LED
}


/**
* Based on the arguement, determine which LED to turn on. Assume that LEDs
* should be off, then select which LEDs should be on. There is an additional
* case of disabling all LEDs.
* @param ledLight: enum related to the LED color (or state), appended with _LED.
**/
void toggleLEDs(_LED ledLight) {
  //Turn off all LEDs
  digitalWrite(YELLOW_LED_PIN, LOW);
  digitalWrite(GREEN_LED_PIN, LOW);
  digitalWrite(RED_LED_PIN, LOW);

  //Select which LED to turn on
  switch (ledLight) {
  case RED_LED:
    digitalWrite(RED_LED_PIN, HIGH);
    break;
  case YELLOW_LED:
    digitalWrite(YELLOW_LED_PIN, HIGH);
    break;
  case GREEN_LED:
    digitalWrite(GREEN_LED_PIN, HIGH);
    break;
  case LED_OFF:
    //Do nothing, given they are already turn off at the beginning
    break;
  }
}

/*
* Check the battery voltage by polling the ADC, the ADCs values for low and
* normal battery level are precalculated to save complexity, give the are 
* relatively easy to calculate. To prevent rapid switching on the low battery
* LED, there is a region between low and high where the LED will do nothing,
* so lets say it temporary falls below the normal thersehold, this will not
* switch the LED off and on quickly.
*/
void checkBattery() {
  //ADC conversion are precalculated to save on computational power.
  //While, yes, this is more rigid, for this project scale where we are
  //just checking if it is below or obove a certain a certain voltage level
  //which make this sufficient.

  //Formuala: To scale the voltage to range that can safety read by the ADC, provided,
  //a 9 volts source, a voltage divide scales the source voltage by approximately 25%,
  //well within below Vcc. Next the voltage is converted into its ADC equivalent, using
  //the formula on p.(256) of the ATmega328p data sheet. Vref = 5 volts, in this case.
  //
  //        ADC_volt = floor[ (330/1330)*(1024/Vref)*V_supply ]
  //
  uint16_t ADC_val = analogRead(BATTERY_VOLTAGE_PIN);

  if(ADC_val > 406) { digitalWrite(LOW_BATTERY_LED, LOW); } //Normal voltage level (above 8 Volts)
  else if (ADC_val < 355) { digitalWrite(LOW_BATTERY_LED, HIGH); } //Low voltage level (below 7 Volts)
}


/**
* Given an enum value related specific action related to the smart locker, prepended with SOUND_, the
* function will set a frequency the buzzer will play at, including the duruation of buzzer. the frequency
* are written, 800 mean a frequency of 800 Hz. 
* @param buzzer: pointer to a buzzer struct
* @param freq: enum related to the action the buzzer will take
**/
void playBuzzer(Buzzer* buzzer, Buzzer_freq freq) {
  uint32_t hz = 0;

  //Avoid reconfiguring and just renew the duration of the buzzer
  if(buzzer->lastFreq == freq) {
    if(freq == SOUND_OFF) { return; } //Continue being off

    TIFR2 = _BV(OCF2A) | _BV(OCF2B) | _BV(TOV2); //Clear interrupt flags
    TCCR2A |= _BV(COM2A0); //Allow for OCR2A to toggle output to buzzer pin

    buzzer->cutOff_time = millis() + (uint64_t)buzzer->time_duration;
    buzzer->isActive = true;
    return; //Exit the function as no further modication is needed
  }

  switch (freq) {
  case SOUND_BUTTON_PRESSED:
    buzzer->time_duration = BUZZER_DURATION_BUTTON_PRESSED;
    hz = 800;
    break;
  case SOUND_PASSWORD_DENIED:
    buzzer->time_duration = BUZZER_DURATION_PASSWORD_DENIED;
    hz = 1200;
    break;
  case SOUND_PASSWORD_ACCEPTED:
    buzzer->time_duration = BUZZER_DURATION_PASSWORD_ACCEPTED;
    hz = 2000;
  case SOUND_MOTOR_FINISHED:
    buzzer->time_duration = BUZZER_DURATION_MOTOR_FINISHED;
    hz = 1500;
    break;
  case SOUND_LOCKDOWN:
    buzzer->time_duration = BUZZER_DURATION_LOCKDOWN;
    hz = 1000;
    break;
  case SOUND_OFF:
    buzzer->time_duration = BUZZER_DURATION_OFF;
    hz = 0;
    break;
  }

  setBuzzer(hz);
  buzzer->cutOff_time = millis() + (uint64_t)buzzer->time_duration;
  buzzer->lastFreq = freq;
  buzzer->isActive = true;
}

/**
* The buzzer frequency and enabling Timer 2 to toggle the output of of the
* buzzer pin.
* @param freq: the frequency the passive to be set to.
**/
void setBuzzer(uint32_t freq) {
  //Clear the timer 2 registers
  TCCR2A = 0;
  TCCR2B = 0;
  OCR2A = 0;

  //If the pin was previous set high, toggle low
  digitalWrite(BUZZER_PIN, LOW);
  
  //If the buzzer is meant to be off, skip the rest of the set up
  if (freq == 0) { return; }

  //Clear the 8-bit counter
  TCNT2 = 0;

  //Calculate the frequency f base on the formula on p.(156) on the ATmega328p
  //data sheet: OCR2A = ( Fclk_io / (2N * f) ) - 1
  //where, Fclk_io is the io clock, f is the desired frequnecy, N is the prescaler
  OCR2A = ( F_CPU / (64*freq) ) - 1; //The prescalar is configured 32 further down

  //Clear interrupt flags
  TIFR2 = _BV(OCF2A) | _BV(OCF2B) | _BV(TOV2);

  //Re-configure Register to be in CTC mode (WGM21) and set OCR2A to toggle it output (square wave)
  TCCR2A = _BV(WGM21) | _BV(COM2A0);

  //Give timer 2 a prescalar of 32
  TCCR2B = _BV(CS21) | _BV(CS20);
}

/**
* Check if the buzzer should be turn off. If so, disconnect Timer 2 from the buzzer pin. 
* @param buzzer: pointer to buzzer struct
**/
void checkBuzzerOffCondition(Buzzer* buzzer) {
  if(!buzzer->isActive) { return; } //The buzzer is not active, meaning its already off

  if(buzzer->cutOff_time < millis()) {
    buzzer->lastFreq = SOUND_OFF;
    buzzer->isActive = false;
    TCCR2A &= ~_BV(COM2A0); //Disable OCR2A from toggling the output of the buzzer pin
    digitalWrite(BUZZER_PIN, LOW);
  }
}
