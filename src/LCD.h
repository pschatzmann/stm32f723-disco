#pragma once
#include <stdint.h>

extern "C" {
#include "Drivers/BSP/32F723EDISCOVERY/stm32f723e_discovery_lcd.h"
}

namespace stm32f723 {

/// LCD orientation, passed to LCD::begin().
enum class LcdOrientation : uint32_t {
  Portrait = LCD_ORIENTATION_PORTRAIT,
  Landscape = LCD_ORIENTATION_LANDSCAPE,
  LandscapeRotated180 = LCD_ORIENTATION_LANDSCAPE_ROT180,
};

/// Text alignment for print(), matching the underlying Line_ModeTypdef.
enum class LcdAlign : uint8_t {
  Center = CENTER_MODE,
  Right = RIGHT_MODE,
  Left = LEFT_MODE,
};

/// High-level Arduino API for the 240x240 ST7789H2 TFT panel on the
/// STM32F723E-Discovery board. Thin wrapper around the STM32Cube BSP LCD
/// driver: color values are RGB565 (see the LCD_COLOR_* constants).
class LCD {
 public:
  /// Resets and initializes the panel. Returns true on success.
  bool begin(LcdOrientation orientation = LcdOrientation::Landscape) {
    return BSP_LCD_InitEx(static_cast<uint32_t>(orientation)) == LCD_OK;
  }

  uint32_t width() { return BSP_LCD_GetXSize(); }
  uint32_t height() { return BSP_LCD_GetYSize(); }

  void displayOn() { BSP_LCD_DisplayOn(); }
  void displayOff() { BSP_LCD_DisplayOff(); }

  void setTextColor(uint16_t color) { BSP_LCD_SetTextColor(color); }
  void setBackColor(uint16_t color) { BSP_LCD_SetBackColor(color); }
  uint16_t textColor() { return BSP_LCD_GetTextColor(); }
  uint16_t backColor() { return BSP_LCD_GetBackColor(); }
  void setFont(sFONT *font) { BSP_LCD_SetFont(font); }
  sFONT *font() { return BSP_LCD_GetFont(); }

  void clear(uint16_t color) { BSP_LCD_Clear(color); }
  void clearLine(uint16_t line) { BSP_LCD_ClearStringLine(line); }

  /// Prints a null-terminated string at a fixed text line (spaced by the
  /// current font's height), left-aligned.
  void printLine(uint16_t line, const char *text) {
    BSP_LCD_DisplayStringAtLine(line, reinterpret_cast<uint8_t *>(const_cast<char *>(text)));
  }

  /// Prints a null-terminated string at a pixel position with the given alignment.
  void print(uint16_t x, uint16_t y, const char *text, LcdAlign align = LcdAlign::Left) {
    BSP_LCD_DisplayStringAt(x, y, reinterpret_cast<uint8_t *>(const_cast<char *>(text)),
                             static_cast<Line_ModeTypdef>(align));
  }

  void drawChar(uint16_t x, uint16_t y, char c) { BSP_LCD_DisplayChar(x, y, static_cast<uint8_t>(c)); }

  uint16_t readPixel(uint16_t x, uint16_t y) { return BSP_LCD_ReadPixel(x, y); }
  void drawPixel(uint16_t x, uint16_t y, uint16_t color) { BSP_LCD_DrawPixel(x, y, color); }

  void drawHLine(uint16_t x, uint16_t y, uint16_t length) { BSP_LCD_DrawHLine(x, y, length); }
  void drawVLine(uint16_t x, uint16_t y, uint16_t length) { BSP_LCD_DrawVLine(x, y, length); }
  void drawLine(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2) { BSP_LCD_DrawLine(x1, y1, x2, y2); }

  void drawRect(uint16_t x, uint16_t y, uint16_t w, uint16_t h) { BSP_LCD_DrawRect(x, y, w, h); }
  void fillRect(uint16_t x, uint16_t y, uint16_t w, uint16_t h) { BSP_LCD_FillRect(x, y, w, h); }

  void drawCircle(uint16_t x, uint16_t y, uint16_t radius) { BSP_LCD_DrawCircle(x, y, radius); }
  void fillCircle(uint16_t x, uint16_t y, uint16_t radius) { BSP_LCD_FillCircle(x, y, radius); }

  void drawEllipse(int x, int y, int xRadius, int yRadius) { BSP_LCD_DrawEllipse(x, y, xRadius, yRadius); }
  void fillEllipse(int x, int y, int xRadius, int yRadius) { BSP_LCD_FillEllipse(x, y, xRadius, yRadius); }

  /// points must contain pointCount entries; the polygon is implicitly closed.
  void drawPolygon(pPoint points, uint16_t pointCount) { BSP_LCD_DrawPolygon(points, pointCount); }
  void fillPolygon(pPoint points, uint16_t pointCount) { BSP_LCD_FillPolygon(points, pointCount); }

  /// Draws a bitmap in the BSP's native format (BMP-style header + pixel data).
  void drawBitmap(uint16_t x, uint16_t y, uint8_t *bitmap) { BSP_LCD_DrawBitmap(x, y, bitmap); }
  /// Draws a raw RGB565 image with no header, `w`x`h` pixels.
  void drawRGBImage(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint8_t *rgb565) {
    BSP_LCD_DrawRGBImage(x, y, w, h, rgb565);
  }
};

}  // namespace stm32f723
