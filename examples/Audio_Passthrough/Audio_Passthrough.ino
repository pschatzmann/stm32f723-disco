// Live mic -> headphone passthrough: Audio is both an input and an
// output at once, so this is just copying bytes from the read side to the
// write side, the same way you'd bridge any two Arduino Streams.
#include "STM32F723Discovery.h"

Audio audio;

void setup() {
  audio.begin(BSP_AUDIO_FREQUENCY_48K, AudioOutputDevice::Headphone, AudioInputDevice::DigitalMic1And2, 70);
}

void loop() {
  uint8_t chunk[256];
  int n = audio.available();
  if (n > 0) {
    if (n > (int)sizeof(chunk)) n = sizeof(chunk);
    size_t got = audio.readBytes(reinterpret_cast<char *>(chunk), n);
    audio.write(chunk, got);
  }
}
