// Blinks the red LED and prints the USER button state, using the standard
// Arduino API. The STM32duino DISCO_F723IE variant already defines LED_RED,
// LED_GREEN and USER_BTN as ordinary digital pins, so no board-specific
// wrapper class is needed for this.
// Board: STMicroelectronics:stm32:Disco (pnum=DISCO_F723IE)

bool ledState = false;

void setup() {
  Serial.begin(115200);
  pinMode(LED_RED, OUTPUT);
  pinMode(LED_GREEN, OUTPUT);
  pinMode(USER_BTN, INPUT);
}

void loop() {
  ledState = !ledState;
  digitalWrite(LED_RED, ledState);
  digitalWrite(LED_GREEN, LOW);
  if (digitalRead(USER_BTN) == HIGH) {
    digitalWrite(LED_GREEN, HIGH);
    Serial.println("USER button pressed");
  }
  delay(500);
}
