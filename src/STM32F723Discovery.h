#pragma once

/// Umbrella header: include this single file to get the whole high-level
/// Arduino API for the STM32F723E-Discovery board (LCD, touchscreen, audio
/// in/out, QSPI flash, PSRAM). All classes live in the stm32f723 namespace;
/// including this header also brings them into scope unqualified so sketches
/// can just write e.g. `LCD lcd;` directly. For LEDs and the USER button,
/// use the standard Arduino API (see the Blink example): the STM32duino
/// DISCO_F723IE variant already defines LED_RED, LED_GREEN and USER_BTN as
/// ordinary digital pins.
///
/// Requires the STM32duino (STMicroelectronics:stm32) Arduino core, board
/// "Discovery" / STM32F723E-DISCOVERY (pnum=DISCO_F723IE).
#include "LCD.h"
#include "TouchScreen.h"
#include "Audio.h"
#include "QSPIFlash.h"
#include "PSRAM.h"
#include "PSRAMAllocator.h"

#if defined(ARDUINO)
using namespace stm32f723;
#endif