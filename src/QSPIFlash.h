#pragma once
#include <stdint.h>

extern "C" {
#include "Drivers/BSP/32F723EDISCOVERY/stm32f723e_discovery_qspi.h"
extern QSPI_HandleTypeDef QSPIHandle;  // defined in stm32f723e_discovery_qspi.c
}

namespace stm32f723 {

/// Geometry of the external QSPI NOR flash (MX25L512), as reported by the flash's JEDEC ID.
using QSPIFlashInfo = QSPI_Info;

/// High-level Arduino API for the external QSPI NOR flash (MX25L512, 64MB)
/// on the STM32F723E-Discovery board.
class QSPIFlash {
 public:
  /// Resets and initializes the QSPI peripheral and flash chip.
  bool begin() { return BSP_QSPI_Init() == QSPI_OK; }
  bool end() { return BSP_QSPI_DeInit() == QSPI_OK; }

  /// Only valid in indirect mode; see enableMemoryMappedMode().
  bool read(uint8_t *data, uint32_t address, uint32_t size) {
    return BSP_QSPI_Read(data, address, size) == QSPI_OK;
  }
  /// Only valid in indirect mode; see enableMemoryMappedMode().
  bool write(uint8_t *data, uint32_t address, uint32_t size) {
    return BSP_QSPI_Write(data, address, size) == QSPI_OK;
  }

  /// Erases a single sub-sector/block starting at `address` (must be block-aligned).
  /// Only valid in indirect mode; see enableMemoryMappedMode().
  bool eraseBlock(uint32_t address) { return BSP_QSPI_Erase_Block(address) == QSPI_OK; }
  bool eraseChip() { return BSP_QSPI_Erase_Chip() == QSPI_OK; }

  /// Waits until a pending program/erase operation completes.
  bool waitUntilReady() {
    uint8_t status;
    do {
      status = BSP_QSPI_GetStatus();
    } while (status == QSPI_BUSY);
    return status == QSPI_OK;
  }

  bool getInfo(QSPIFlashInfo &info) { return BSP_QSPI_GetInfo(&info) == QSPI_OK; }

  /// Switches the QSPI peripheral into memory-mapped mode: flash contents
  /// become directly readable as ordinary memory at mappedAddress(), instead
  /// of through read(). While memory-mapped, read()/write()/eraseBlock()/
  /// eraseChip() will NOT work — call disableMemoryMappedMode() first to
  /// return to indirect mode before using them again.
  bool enableMemoryMappedMode() {
    bool ok = BSP_QSPI_EnableMemoryMappedMode() == QSPI_OK;
    if (ok) memoryMapped_ = true;
    return ok;
  }

  /// Aborts memory-mapped mode and returns the QSPI peripheral to indirect
  /// mode. Safe to call even if not currently memory-mapped.
  bool disableMemoryMappedMode() {
    bool ok = HAL_QSPI_Abort(&QSPIHandle) == HAL_OK;
    if (ok) memoryMapped_ = false;
    return ok;
  }

  /// True after a successful enableMemoryMappedMode(), until
  /// disableMemoryMappedMode() is called.
  bool isMemoryMapped() const { return memoryMapped_; }

  /// Base address the flash is mapped to while memory-mapped: valid bytes
  /// are mappedAddress()[0] .. mappedAddress()[getInfo().FlashSize - 1].
  /// Only meaningful (and safe to dereference) after enableMemoryMappedMode()
  /// has succeeded.
  static const uint8_t *mappedAddress() { return reinterpret_cast<const uint8_t *>(QSPI_BASE); }

 private:
  bool memoryMapped_ = false;
};

}  // namespace stm32f723
