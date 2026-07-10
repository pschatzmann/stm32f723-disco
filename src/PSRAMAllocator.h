#pragma once
#include <stddef.h>
#if defined(__EXCEPTIONS)
#include <new>
#endif
#include "PSRAM.h"

namespace stm32f723 {

namespace detail {
// Reports and halts on a PSRAM allocation failure when exceptions aren't
// available to signal it the normal C++ way. Defined in PSRAM.cpp.
[[noreturn]] void psramAllocationFailed(size_t requestedBytes);
}  // namespace detail

/// A std::allocator-compatible C++ allocator that draws memory from PSRAM
/// via ps_malloc()/ps_free(), so it can back STL containers, e.g.:
///
///   std::vector<int, stm32f723::PsramAllocator<int>> v;
///   using PsramString = std::basic_string<char, std::char_traits<char>,
///                                          stm32f723::PsramAllocator<char>>;
///
/// Arduino/STM32duino builds compile with exceptions disabled by default, so
/// allocation failure can't throw std::bad_alloc() as the C++ standard
/// normally requires for allocate(): doing so here instead of e.g. silently
/// returning a null/invalid pointer (which a container would then
/// dereference) prints an error over Serial and halts. If exceptions are
/// enabled for your build, allocate() throws std::bad_alloc() as usual.
template <typename T>
class PsramAllocator {
 public:
  using value_type = T;

  PsramAllocator() noexcept = default;
  template <typename U>
  PsramAllocator(const PsramAllocator<U> &) noexcept {}

  T *allocate(size_t n) {
    if (n == 0) return nullptr;
    if (n > static_cast<size_t>(-1) / sizeof(T)) {
      failAllocation(n * sizeof(T));
    }
    void *ptr = ps_malloc(n * sizeof(T));
    if (!ptr) failAllocation(n * sizeof(T));
    return static_cast<T *>(ptr);
  }

  void deallocate(T *ptr, size_t) noexcept { ps_free(ptr); }

  template <typename U>
  bool operator==(const PsramAllocator<U> &) const noexcept {
    return true;  // stateless: any two PsramAllocators manage the same pool
  }
  template <typename U>
  bool operator!=(const PsramAllocator<U> &other) const noexcept {
    return !(*this == other);
  }

 private:
  [[noreturn]] static void failAllocation(size_t requestedBytes) {
#if defined(__EXCEPTIONS)
    (void)requestedBytes;
    throw std::bad_alloc();
#else
    detail::psramAllocationFailed(requestedBytes);
#endif
  }
};

}  // namespace stm32f723
