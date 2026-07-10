// Manages external PSRAM with a familiar ESP32-style heap allocator API:
// ps_malloc(), ps_calloc(), ps_realloc(), ps_free(). The PSRAM controller is
// initialized lazily on first use, so there's no need to call PSRAM::begin().
#include <string.h>
#include "STM32F723Discovery.h"

void setup() {
  Serial.begin(115200);
  while (!Serial) {}

  uint32_t *numbers = static_cast<uint32_t *>(ps_calloc(64, sizeof(uint32_t)));
  if (!numbers) {
    Serial.println("ps_calloc failed");
    return;
  }
  for (uint32_t i = 0; i < 64; i++) numbers[i] = i * i;

  numbers = static_cast<uint32_t *>(ps_realloc(numbers, 128 * sizeof(uint32_t)));
  if (!numbers) {
    Serial.println("ps_realloc failed");
    return;
  }
  for (uint32_t i = 64; i < 128; i++) numbers[i] = i * i;

  Serial.print("numbers[100] = ");
  Serial.println(numbers[100]);  // 10000
  ps_free(numbers);

  char *scratch = static_cast<char *>(ps_malloc(256));
  if (scratch) {
    strcpy(scratch, "hello from PSRAM");
    Serial.println(scratch);
    ps_free(scratch);
  }
}

void loop() {}
