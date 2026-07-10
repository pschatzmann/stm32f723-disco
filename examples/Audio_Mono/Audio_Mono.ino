// Live mic -> headphone passthrough using mono PCM: begin(..., channels=1)
// keeps the hardware running in its native stereo mode but adapts write()/
// read() to speak single-channel audio -- half the bytes to move for the
// same duration of sound, at the cost of an averaged-down (not true L/R)
// capture and a duplicated (not true stereo) playback signal.
#include "STM32F723Discovery.h"

Audio audio;

void setup() {
  audio.begin(BSP_AUDIO_FREQUENCY_48K, AudioOutputDevice::Headphone, AudioInputDevice::DigitalMic1And2, 70,
              /*channels=*/1);
}

void loop() {
  uint8_t chunk[128];
  int n = audio.available();
  if (n > 0) {
    if (n > (int)sizeof(chunk)) n = sizeof(chunk);
    size_t got = audio.readBytes(reinterpret_cast<char *>(chunk), n);
    audio.write(chunk, got);
  }
}
