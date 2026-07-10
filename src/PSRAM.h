#pragma once
#include <stddef.h>
#include <stdint.h>

extern "C" {
#include "Drivers/BSP/32F723EDISCOVERY/stm32f723e_discovery_psram.h"
}

namespace stm32f723 {

/// High-level Arduino API for the external PSRAM (accessed over FMC) on the
/// STM32F723E-Discovery board. Data is transferred 16 bits at a time.
class PSRAM {
 public:
  bool begin() { return BSP_PSRAM_Init() == 0; }
  bool end() { return BSP_PSRAM_DeInit() == 0; }

  bool read(uint32_t address, uint16_t *data, uint32_t count) {
    return BSP_PSRAM_ReadData(address, data, count) == 0;
  }
  bool write(uint32_t address, uint16_t *data, uint32_t count) {
    return BSP_PSRAM_WriteData(address, data, count) == 0;
  }

  /// DMA variants: return immediately, transfer continues in the background.
  bool readDMA(uint32_t address, uint16_t *data, uint32_t count) {
    return BSP_PSRAM_ReadData_DMA(address, data, count) == 0;
  }
  bool writeDMA(uint32_t address, uint16_t *data, uint32_t count) {
    return BSP_PSRAM_WriteData_DMA(address, data, count) == 0;
  }
};

}  // namespace stm32f723

/// Heap-style allocators over the external PSRAM (ESP32 ps_malloc()-family
/// naming, so ESP32 sketches that manage PSRAM this way port with no code
/// changes). Backed by a simple first-fit free-list allocator that manages
/// the whole PSRAM_DEVICE_SIZE region; the FMC controller is initialized
/// lazily on first use, so no explicit PSRAM::begin() is required. Not
/// interrupt-safe: don't call these from an ISR or share across threads
/// without your own locking.

/// True if `ptr` falls inside the PSRAM's mapped address range
/// [PSRAM_DEVICE_ADDR, PSRAM_DEVICE_ADDR + PSRAM_DEVICE_SIZE). Doesn't
/// verify `ptr` is actually the start of a live allocation, only that it
/// could be PSRAM-backed memory as opposed to, say, a regular malloc()/stack
/// pointer.
bool is_psram(void *ptr);

/// Allocates `size` bytes from PSRAM. Returns nullptr if there isn't enough
/// contiguous free space.
void *ps_malloc(size_t size);

/// Allocates zero-initialized memory for `n` elements of `size` bytes each.
void *ps_calloc(size_t n, size_t size);

/// Resizes a PSRAM allocation in place when possible, otherwise moves it;
/// contents up to the smaller of the old and new sizes are preserved.
/// `ptr` must have been returned by ps_malloc()/ps_calloc()/ps_realloc(), or
/// be nullptr (in which case this behaves like ps_malloc()).
void *ps_realloc(void *ptr, size_t size);

/// Frees memory allocated by ps_malloc()/ps_calloc()/ps_realloc(). No-op if
/// ptr is nullptr or if !is_psram(ptr) (a pointer this allocator never
/// handed out, e.g. from the regular heap or the stack).
void ps_free(void *ptr);
