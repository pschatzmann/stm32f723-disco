#include "PSRAM.h"
#include <Arduino.h>
#include <string.h>

// A minimal first-fit, address-ordered free-list allocator over the whole
// PSRAM_DEVICE_SIZE region. Each block (free or in use) is prefixed by a
// BlockHeader; ps_malloc()/ps_free() splice/split/merge that list. No
// locking: not safe to call from an ISR or from more than one thread.
namespace {

struct BlockHeader {
  size_t size;         // usable payload size, in bytes
  BlockHeader *prev;    // address-order neighbor, or nullptr at the pool start
  BlockHeader *next;    // address-order neighbor, or nullptr at the pool end
  bool free;
};

constexpr size_t kAlign = 8;
constexpr size_t kHeaderSize = (sizeof(BlockHeader) + kAlign - 1) & ~(kAlign - 1);

BlockHeader *poolHead = nullptr;
bool psramReady = false;

size_t alignUp(size_t n) { return (n + kAlign - 1) & ~(kAlign - 1); }

void ensureReady() {
  if (psramReady) return;
  if (BSP_PSRAM_Init() != 0) return;  // leave not-ready; caller can retry later

  poolHead = reinterpret_cast<BlockHeader *>(PSRAM_DEVICE_ADDR);
  poolHead->size = PSRAM_DEVICE_SIZE - kHeaderSize;
  poolHead->prev = nullptr;
  poolHead->next = nullptr;
  poolHead->free = true;
  psramReady = true;
}

// Absorbs block->next into block if it exists and is free. Declared ahead of
// splitBlock() so the latter can re-coalesce after splitting.
void mergeWithNext(BlockHeader *block) {
  BlockHeader *next = block->next;
  if (!next || !next->free) return;
  block->size += kHeaderSize + next->size;
  block->next = next->next;
  if (block->next) block->next->prev = block;
}

// Carves an allocated block of `size` bytes off the front of `block`,
// turning the remainder into a new free block right after it. Only call
// when block->size >= size + kHeaderSize + kAlign. The remainder may end up
// next to an already-free block (e.g. when shrinking an allocation that
// happened to sit right before free space), so it re-coalesces to keep the
// "no two adjacent free blocks" invariant that ps_free()/ps_realloc() rely on.
void splitBlock(BlockHeader *block, size_t size) {
  uint8_t *payload = reinterpret_cast<uint8_t *>(block) + kHeaderSize;
  BlockHeader *rest = reinterpret_cast<BlockHeader *>(payload + size);
  rest->size = block->size - size - kHeaderSize;
  rest->free = true;
  rest->prev = block;
  rest->next = block->next;
  if (rest->next) rest->next->prev = rest;
  block->next = rest;
  block->size = size;
  mergeWithNext(rest);
}

}  // namespace

bool is_psram(void *ptr) {
  uintptr_t addr = reinterpret_cast<uintptr_t>(ptr);
  return addr >= PSRAM_DEVICE_ADDR && addr < (PSRAM_DEVICE_ADDR + PSRAM_DEVICE_SIZE);
}

void *ps_malloc(size_t size) {
  if (size == 0) size = 1;
  size = alignUp(size);

  ensureReady();
  if (!psramReady) return nullptr;

  for (BlockHeader *block = poolHead; block; block = block->next) {
    if (!block->free || block->size < size) continue;
    if (block->size >= size + kHeaderSize + kAlign) splitBlock(block, size);
    block->free = false;
    return reinterpret_cast<uint8_t *>(block) + kHeaderSize;
  }
  return nullptr;
}

void *ps_calloc(size_t n, size_t size) {
  if (n != 0 && size > static_cast<size_t>(-1) / n) return nullptr;  // overflow guard
  size_t total = n * size;
  void *ptr = ps_malloc(total);
  if (ptr) memset(ptr, 0, total);
  return ptr;
}

void ps_free(void *ptr) {
  if (!ptr || !is_psram(ptr)) return;  // not ours: never held a BlockHeader, don't touch it
  BlockHeader *block = reinterpret_cast<BlockHeader *>(reinterpret_cast<uint8_t *>(ptr) - kHeaderSize);
  block->free = true;
  mergeWithNext(block);
  if (block->prev && block->prev->free) mergeWithNext(block->prev);
}

void *ps_realloc(void *ptr, size_t size) {
  if (!ptr) return ps_malloc(size);
  if (!is_psram(ptr)) return nullptr;  // not an allocation we own; refuse rather than corrupt memory
  if (size == 0) {
    ps_free(ptr);
    return nullptr;
  }
  size = alignUp(size);

  BlockHeader *block = reinterpret_cast<BlockHeader *>(reinterpret_cast<uint8_t *>(ptr) - kHeaderSize);
  if (block->size >= size) {
    if (block->size >= size + kHeaderSize + kAlign) splitBlock(block, size);
    return ptr;
  }

  // Try to grow in place by absorbing a free next-neighbor before copying.
  if (block->next && block->next->free && block->size + kHeaderSize + block->next->size >= size) {
    mergeWithNext(block);
    if (block->size >= size + kHeaderSize + kAlign) splitBlock(block, size);
    return ptr;
  }

  void *newPtr = ps_malloc(size);
  if (!newPtr) return nullptr;
  memcpy(newPtr, ptr, block->size < size ? block->size : size);
  ps_free(ptr);
  return newPtr;
}

namespace stm32f723 {
namespace detail {

void psramAllocationFailed(size_t requestedBytes) {
  Serial.print("PSRAM allocation failed: ");
  Serial.print(requestedBytes);
  Serial.println(" bytes requested. Halting (exceptions are disabled, so this "
                  "can't be signaled as a std::bad_alloc).");
  while (true) {
  }
}

}  // namespace detail
}  // namespace stm32f723
