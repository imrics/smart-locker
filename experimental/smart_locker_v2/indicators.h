#ifndef INDICTORS_H
#define INDICTORS_H

/* LEDs */
#define RED_LED_PIN 5
#define YELLOW_LED_PIN 6
#define GREEN_LED_PIN 7
#define LOW_BATTERY_LED 8

/* Pins */
#define BUZZER_PIN 11 // Used by timer2 (OCR2A)
#define BATTERY_VOLTAGE_PIN A2

/* Duration Time */
#define BUZZER_DURATION_BUTTON_PRESSED 200
#define BUZZER_DURATION_PASSWORD_DENIED 500
#define BUZZER_DURATION_PASSWORD_ACCEPTED 500
#define BUZZER_DURATION_MOTOR_FINISHED 300
#define BUZZER_DURATION_LOCKDOWN 1000
#define BUZZER_DURATION_OFF 0

typedef enum _LED { RED_LED, YELLOW_LED, GREEN_LED, LED_OFF };

typedef enum Buzzer_freq { 
  SOUND_BUTTON_PRESSED,  
  SOUND_PASSWORD_DENIED, 
  SOUND_PASSWORD_ACCEPTED,
  SOUND_MOTOR_FINISHED,
  SOUND_LOCKDOWN,
  SOUND_OFF
};

typedef struct _Buzzer {
  Buzzer_freq lastFreq;
  uint16_t time_duration;
  uint64_t cutOff_time;
  bool isActive;
} Buzzer;

Buzzer buzzerConstruct();

void initIndicators();
void turnOffIndicators(Buzzer* buzzer);

void toggleLEDs(_LED ledLight);

void playBuzzer(Buzzer* buzzer, Buzzer_freq freq);
void setBuzzer(uint16_t freq);
void checkBuzzerOffCondition(Buzzer* buzzer);

void checkBattery();

#endif
