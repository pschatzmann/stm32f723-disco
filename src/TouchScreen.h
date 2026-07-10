#pragma once
#include <stdint.h>

extern "C" {
#include "Drivers/BSP/32F723EDISCOVERY/stm32f723e_discovery_ts.h"
}

namespace stm32f723 {

/// A single touch point, in panel pixel coordinates.
struct TouchPoint {
  uint16_t x = 0;
  uint16_t y = 0;
};

/// Snapshot of the touch panel state, as returned by TouchScreen::read().
struct TouchState {
  uint8_t touchCount = 0;               ///< 0, 1 or 2 simultaneous touches
  TouchPoint points[TS_MAX_NB_TOUCH];   ///< valid entries: [0, touchCount)

  bool touched() const { return touchCount > 0; }
  /// Convenience accessor for the primary (first) touch point.
  const TouchPoint &primary() const { return points[0]; }
};

/// High-level Arduino API for the FT6x06/FT3x67 capacitive touch panel on the
/// STM32F723E-Discovery board (auto-detected by BSP_TS_Init).
class TouchScreen {
 public:
  /// sizeX/sizeY must match the LCD resolution used for coordinate scaling.
  bool begin(uint16_t sizeX, uint16_t sizeY, uint8_t orientation = TS_ORIENTATION_LANDSCAPE) {
    return BSP_TS_InitEx(sizeX, sizeY, orientation) == TS_OK;
  }

  /// Enables the touch controller's interrupt pin (TS_INT).
  bool enableInterrupt() { return BSP_TS_ITConfig() == TS_OK; }

  /// Polls the controller and returns the current touch state.
  TouchState read() {
    TS_StateTypeDef raw;
    BSP_TS_GetState(&raw);

    TouchState state;
    state.touchCount = raw.touchDetected;
    for (uint32_t i = 0; i < TS_MAX_NB_TOUCH; i++) {
      state.points[i].x = raw.touchX[i];
      state.points[i].y = raw.touchY[i];
    }
    return state;
  }
};

}  // namespace stm32f723
