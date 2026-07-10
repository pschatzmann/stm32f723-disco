// Plays a continuous sine tone through the headphone output using
// Audio, an Arduino Stream: just keep write()-ing PCM samples and the
// double-buffered DMA refill happens internally. This sketch never reads,
// so it opens Audio playback-only (AudioInputDevice::None) rather
// than paying for a microphone DMA stream it wouldn't use.
#include <math.h>
#include "STM32F723Discovery.h"

Audio audio;

constexpr uint32_t kSampleRate = 48000;
constexpr float kToneHz = 440.0f;

// Direct digital synthesis: a precomputed one-cycle sine table, walked with
// a fixed-point phase accumulator. This keeps the hot loop down to an
// integer add/shift/lookup per sample -- no floating point, and in
// particular no sinf() call per sample. That matters here because this
// core's FPU is single-precision-only; if the C library's sinf()
// implementation promotes to double internally (common, for accuracy), each
// call pays for software-emulated double-precision math, which is easily
// expensive enough to become the actual throughput ceiling around
// 44.1-48kHz (symptom: clean audio at lower sample rates, breaking up as
// you approach 48kHz) even with generously sized buffers.
constexpr uint16_t kTableBits = 8;
constexpr uint16_t kTableSize = 1 << kTableBits;  // 256 entries
int16_t sineTable[kTableSize];
uint32_t phaseIncrement;  // Q(32-kTableBits) fixed-point step per sample

// Generate and write a whole chunk of frames per write() call instead of one
// 4-byte stereo frame at a time: at 48kHz that's ~48000 write() calls/sec
// worth of per-call overhead (virtual dispatch, ring-buffer bookkeeping) for
// 4 bytes of payload each.
constexpr uint16_t kChunkFrames = 128;

void setup() {
  for (uint16_t i = 0; i < kTableSize; i++) {
    sineTable[i] = static_cast<int16_t>(sinf(2.0f * PI * i / kTableSize) * 8000);
  }
  phaseIncrement = static_cast<uint32_t>((static_cast<uint64_t>(kToneHz) << 32) / kSampleRate);

  audio.begin(kSampleRate, AudioOutputDevice::Headphone, AudioInputDevice::None, 70);
}

void loop() {
  static uint32_t phase = 0;

  while (audio.availableForWrite() >= (int)(kChunkFrames * 2 * sizeof(int16_t))) {
    int16_t chunk[kChunkFrames * 2];
    for (uint16_t i = 0; i < kChunkFrames; i++) {
      int16_t sample = sineTable[phase >> (32 - kTableBits)];
      chunk[2 * i] = sample;      // left
      chunk[2 * i + 1] = sample;  // right
      phase += phaseIncrement;
    }
    audio.write(reinterpret_cast<uint8_t *>(chunk), sizeof(chunk));
  }
}
