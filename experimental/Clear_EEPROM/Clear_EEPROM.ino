void setup() {
  // put your setup code here, to run once:
  Serial.begin(9600);
}

void loop() {
  // put your main code here, to run repeatedly:
  uint8_t zeros[1023] = {0};

  EEPROM_update_array(zeros, 1024, 0);
  Serial.println("EEPROM clear to all zeros");
  while(1);
}
