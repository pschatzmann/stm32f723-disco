// Erases a block, writes a pattern, then reads it back from the external
// QSPI NOR flash (MX25L512).
#include "STM32F723Discovery.h"

QSPIFlash flash;

void setup() {
  Serial.begin(115200);
  while (!Serial) {}

  if (!flash.begin()) {
    Serial.println("QSPI init failed");
    return;
  }

  QSPIFlashInfo info;
  flash.getInfo(info);
  Serial.print("Flash size: ");
  Serial.println(info.FlashSize);

  const uint32_t address = 0;
  flash.eraseBlock(address);
  flash.waitUntilReady();

  uint8_t writeBuf[16];
  for (uint8_t i = 0; i < sizeof(writeBuf); i++) writeBuf[i] = i;
  flash.write(writeBuf, address, sizeof(writeBuf));
  flash.waitUntilReady();

  uint8_t readBuf[16] = {0};
  flash.read(readBuf, address, sizeof(readBuf));

  for (uint8_t i = 0; i < sizeof(readBuf); i++) {
    Serial.print(readBuf[i]);
    Serial.print(' ');
  }
  Serial.println();
}

void loop() {}
