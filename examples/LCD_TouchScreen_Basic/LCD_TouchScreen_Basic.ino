// Draws a dot under your finger on the touch panel.
#include "STM32F723Discovery.h"

LCD lcd;
TouchScreen touch;

void setup() {
  lcd.begin(LcdOrientation::Landscape);
  lcd.clear(LCD_COLOR_WHITE);
  touch.begin(lcd.width(), lcd.height());
}

void loop() {
  TouchState state = touch.read();
  if (state.touched()) {
    lcd.fillCircle(state.primary().x, state.primary().y, 3);
  }
  delay(20);
}
