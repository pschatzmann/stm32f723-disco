// Writes a pattern to external PSRAM and reads it back.
#include "STM32F723Discovery.h"

PSRAM psram;

void setup() {
  Serial.begin(115200);
  while (!Serial) {}

  if (!psram.begin()) {
    Serial.println("PSRAM init failed");
    return;
  }

  uint16_t writeBuf[16];
  for (uint16_t i = 0; i < 16; i++) writeBuf[i] = i * 100;
  psram.write(0, writeBuf, 16);

  uint16_t readBuf[16] = {0};
  psram.read(0, readBuf, 16);

  for (uint16_t i = 0; i < 16; i++) {
    Serial.print(readBuf[i]);
    Serial.print(' ');
  }
  Serial.println();
}

void loop() {}
