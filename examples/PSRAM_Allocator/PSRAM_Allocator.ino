// Backs STL containers with external PSRAM using stm32f723::PsramAllocator,
// a std::allocator-compatible C++ allocator built on ps_malloc()/ps_free().
#include <vector>
#include <string>
#include "STM32F723Discovery.h"

// Aliases are optional, but make the intent obvious at the call site.
using PsramIntVector = std::vector<int, PsramAllocator<int>>;
using PsramString = std::basic_string<char, std::char_traits<char>, PsramAllocator<char>>;

void setup() {
  Serial.begin(115200);
  while (!Serial) {}

  PsramIntVector numbers;
  for (int i = 0; i < 1000; i++) numbers.push_back(i * i);
  Serial.print("numbers[999] = ");
  Serial.println(numbers[999]);  // 998001

  PsramString text = "This std::string lives in external PSRAM, not internal RAM.";
  Serial.println(text.c_str());
}

void loop() {}
