// Writes a pattern via indirect mode, then switches the external QSPI flash
// into memory-mapped mode and reads it back through a plain pointer instead
// of flash.read(). Memory-mapped mode is read-only and blocks indirect
// operations (read/write/erase) while active, so we leave it before doing
// anything else.
#include "STM32F723Discovery.h"

QSPIFlash flash;

void setup() {
  Serial.begin(115200);
  while (!Serial) {}

  if (!flash.begin()) {
    Serial.println("QSPI init failed");
    return;
  }

  const uint32_t address = 0;
  flash.eraseBlock(address);
  flash.waitUntilReady();

  uint8_t writeBuf[16];
  for (uint8_t i = 0; i < sizeof(writeBuf); i++) writeBuf[i] = i;
  flash.write(writeBuf, address, sizeof(writeBuf));
  flash.waitUntilReady();

  if (!flash.enableMemoryMappedMode()) {
    Serial.println("Failed to enable memory-mapped mode");
    return;
  }

  const uint8_t *mapped = QSPIFlash::mappedAddress();
  Serial.print("Memory-mapped bytes: ");
  bool ok = true;
  for (uint8_t i = 0; i < sizeof(writeBuf); i++) {
    Serial.print(mapped[address + i]);
    Serial.print(' ');
    if (mapped[address + i] != writeBuf[i]) ok = false;
  }
  Serial.println();
  Serial.println(ok ? "Matches what was written." : "Mismatch!");

  // Leave memory-mapped mode so read()/write()/erase*() work again.
  flash.disableMemoryMappedMode();
}

void loop() {}
