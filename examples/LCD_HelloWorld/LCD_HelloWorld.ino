// Draws text and basic shapes on the ST7789H2 TFT panel.
#include "STM32F723Discovery.h"

LCD lcd;

void setup() {
  lcd.begin(LcdOrientation::Landscape);
  lcd.clear(LCD_COLOR_WHITE);

  lcd.setBackColor(LCD_COLOR_WHITE);
  lcd.setTextColor(LCD_COLOR_BLUE);
  lcd.print(10, 10, "Hello, STM32F723!", LcdAlign::Left);

  lcd.setTextColor(LCD_COLOR_BLACK);
  lcd.drawRect(5, 5, lcd.width() - 10, lcd.height() - 10);
  lcd.fillCircle(lcd.width() / 2, lcd.height() / 2, 20);

  lcd.setTextColor(LCD_COLOR_RED);
  lcd.printLine(2, "Line 2 text");
}

void loop() {}
