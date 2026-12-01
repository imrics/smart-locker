#include "EEPROM_lib.h"

void setup() {
  // put your setup code here, to run once:
  Serial.begin(9600);
}

void loop() {
  // put your main code here, to run repeatedly:

  /* Password */
  //The typed password is: 0000
  char cstr[64];
  String defaultPassword = "a7d351f3de399c746064a53c69959ab10312a003ec63985bcd86fb6dc1c402d5";
  defaultPassword.toUpperCase();

  EEPROM_update_array((uint8_t*)defaultPassword.c_str(), 65, 0);
  EEPROM_retrieve(cstr, 64, 0);
  for(int i = 0; i < 64; i++) { Serial.print(defaultPassword[i]); }
  Serial.println();

  /* Salt */
  //Salt: 0000 0000 0000 0000 (character 0)
  char salt[16];
  char saltTest[16];
  saltTest[16] = '\0'; //null terminator
  for(int i = 0; i < 16; i++) { salt[i] = '0'; }
  EEPROM_update_array(salt, 16, 500);
  EEPROM_retrieve(saltTest, 16, 500);
  for(int i = 0; i < 16; i++) { Serial.print(saltTest[i]); }
  Serial.println();
  
  //Counter: 0
  char counter = 0;
  char counterTest = '1';

  EEPROM_update(counter, 600);
  EEPROM_read(&counterTest, 600);
  Serial.println(counterTest);

  while(1);
}
