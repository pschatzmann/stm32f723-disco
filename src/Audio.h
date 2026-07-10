#pragma once
#include <stddef.h>
#include <stdint.h>
#include <Stream.h>

extern "C" {
#include "Drivers/BSP/32F723EDISCOVERY/stm32f723e_discovery_audio.h"
}

namespace stm32f723 {

/// Output routing for Audio::begin(). None disables playback entirely
/// (input-only/record-only mode): write()/availableForWrite() then always
/// report no space, and no output DMA is started.
enum class AudioOutputDevice : uint16_t {
  None = 0x0000,
  Speaker = OUTPUT_DEVICE_SPEAKER,
  Headphone = OUTPUT_DEVICE_HEADPHONE,
  Both = OUTPUT_DEVICE_BOTH,
  Auto = OUTPUT_DEVICE_AUTO,
};

/// Input routing for Audio::begin(). None disables recording entirely
/// (output-only/playback-only mode): available()/read() then always report
/// no data, and no input DMA is started.
enum class AudioInputDevice : uint16_t {
  None = 0x0000,
  DigitalMic1 = INPUT_DEVICE_DIGITAL_MICROPHONE_1,
  DigitalMic2 = INPUT_DEVICE_DIGITAL_MICROPHONE_2,
  Line1 = INPUT_DEVICE_INPUT_LINE_1,
  Line2 = INPUT_DEVICE_INPUT_LINE_2,
  DigitalMic1And2 = INPUT_DEVICE_DIGITAL_MIC1_MIC2,
};

/// How stop() powers down the codec.
enum class CodecPowerDown : uint32_t {
  Software = CODEC_PDWN_SW,  ///< registers only; no re-init needed on restart
  Hardware = CODEC_PDWN_HW,  ///< full physical shutdown; codec must be reconfigured
};

/// Full-duplex Arduino Stream over the WM8994 audio codec (SAI2 + DMA):
/// write() queues 16-bit PCM samples for playback (headphone/speaker) while
/// available()/read() pull captured PCM samples (mic/line-in) -- both at
/// once, since it's one Stream backed by one full-duplex codec. Bytes are
/// raw interleaved 16-bit PCM at the sample rate and channel count passed
/// to begin(); there's no header/framing, so keep writes/reads in whole
/// samples (2 bytes) or whole frames (2 bytes mono / 4 bytes stereo) to
/// stay in phase.
///
/// The hardware (SAI framing, WM8994 codec routing) is always stereo --
/// begin(..., channels=1) doesn't reconfigure it, it adds a software
/// conversion layer in write()/read(): each mono sample you write is
/// duplicated to L+R before reaching the codec, and each captured L+R pair
/// is averaged down to one sample before reaching read(). availableForWrite()/
/// available() report byte counts in *your* channel count, not the
/// hardware's, so this is transparent either way.
///
/// Internally, two fixed hardware DMA buffers are looped continuously by
/// the SAI/DMA hardware; ISR callbacks refill/drain them from two software
/// ring buffers that write()/read() actually talk to, decoupling your
/// sketch's timing from the hardware's fixed DMA cadence:
///  - On playback underrun (you haven't written data fast enough), silence
///    is output rather than stale/garbage audio.
///  - On record overrun (you haven't read data fast enough), the newest
///    captured audio is dropped rather than overwriting unread data.
///
/// write()/read()/readBytes() all block up to setTimeout() (1000ms by
/// default) waiting to move the full requested length -- e.g. a codec
/// handing you a whole decoded frame per write() call (an MP3 decoder's
/// 1152-sample/4608-byte frames, say) doesn't need to check the return
/// value and retry a short write itself, as long as that frame is smaller
/// than the ring buffer and setTimeout() is generous enough for the ring to
/// actually drain that much audio in real time. They return fewer bytes
/// than requested only if setTimeout() elapses first (nothing draining the
/// ring -- e.g. paused, or DMA otherwise stalled) or if the given direction
/// isn't enabled.
///
/// Only one Audio should be active (begin()'d) at a time -- there's a
/// single physical codec on the board.
class Audio : public Stream {
 public:
  /// dmaFrames: stereo frames (L+R samples) per hardware DMA half-buffer;
  /// bigger means a coarser but more xrun-tolerant refill/drain cadence (more
  /// wall-clock time between successive ISR refill/drain deadlines, at the
  /// cost of latency and a bit more RAM). txQueueBytes/rxQueueBytes: software
  /// ring buffer sizes backing write()/read() respectively -- bigger means
  /// more slack against jitter in how promptly your sketch calls write()/
  /// read(), again at the cost of latency and RAM.
  ///
  /// The defaults (1024 frames, 16 KB rings) give ~85ms of buffering at
  /// 48kHz stereo -- comfortable headroom for e.g. writing a chunk of
  /// samples per loop() iteration rather than one sample at a time (which
  /// pays per-call overhead for almost no payload and is the usual cause of
  /// underrun glitches at 44.1/48kHz that don't show up at lower rates,
  /// since the same fixed byte budget drains faster). If you still see
  /// underruns at high sample rates with large buffers, look at what else
  /// loop() is doing between write() calls rather than raising these
  /// further indefinitely.
  explicit Audio(size_t dmaFrames = 1024, size_t txQueueBytes = 16384, size_t rxQueueBytes = 16384);
  ~Audio();

  Audio(const Audio &) = delete;
  Audio &operator=(const Audio &) = delete;

  /// Initializes the codec and starts DMA for whichever of playback/
  /// recording you ask for -- pass AudioOutputDevice::None for a
  /// record-only stream, AudioInputDevice::None for a playback-only stream,
  /// or leave both at their defaults for full duplex. Passing None for both
  /// fails (nothing to do). Playback starts out silent; recording starts
  /// filling the read()-side queue immediately. Returns false if the
  /// ring/DMA buffers needed for the requested direction(s) couldn't be
  /// allocated (see the constructor), channels isn't 1 or 2, or the codec
  /// failed to initialize.
  ///
  /// channels selects the PCM format write()/read() speak: 2 (default) for
  /// interleaved stereo matching the hardware directly, or 1 for mono (see
  /// the class comment for how that's adapted in software). The hardware
  /// itself is always driven as stereo either way.
  bool begin(uint32_t sampleRate = BSP_AUDIO_FREQUENCY_48K,
             AudioOutputDevice outputDevice = AudioOutputDevice::Headphone,
             AudioInputDevice inputDevice = AudioInputDevice::DigitalMic1And2,
             uint8_t volume = 60, uint8_t channels = 2);
  void end();
  bool isRunning() const { return running_; }
  bool isOutputEnabled() const { return outputEnabled_; }
  bool isInputEnabled() const { return inputEnabled_; }
  /// PCM channel count write()/read() speak, as passed to begin() (1 or 2).
  uint8_t channels() const { return channels_; }

  // ---- Print: write() queues PCM for playback ----
  size_t write(uint8_t byte) override;
  size_t write(const uint8_t *buffer, size_t size) override;
  /// Free space in the playback queue, in bytes.
  int availableForWrite() override;
  /// Blocks until the playback queue has fully drained to the DMA hardware.
  void flush() override;

  // ---- Stream: read()/available() pull captured PCM ----
  int available() override;
  int read() override;
  int peek() override;
  size_t readBytes(char *buffer, size_t length) override;

  // ---- Codec controls ----
  bool setVolume(uint8_t volume);
  bool setMute(bool mute);
  bool pause();
  bool resume();
  bool stop(CodecPowerDown option = CodecPowerDown::Software);

  // Internal: ISR-context trampolines wired to the BSP's weak DMA
  // callbacks in Audio.cpp. Not part of the public API.
  static void _onOutHalfTransfer();
  static void _onOutTransferComplete();
  static void _onInHalfTransfer();
  static void _onInTransferComplete();

 private:
  class RingBuffer;  // SPSC byte ring buffer; defined in Audio.cpp

  RingBuffer *txRing_ = nullptr;
  RingBuffer *rxRing_ = nullptr;
  int16_t *txDma_ = nullptr;
  int16_t *rxDma_ = nullptr;
  size_t dmaHalfSamples_ = 0;  // interleaved samples (frames * 2 channels) per DMA half-buffer
  bool running_ = false;
  bool outputEnabled_ = false;
  bool inputEnabled_ = false;
  uint8_t channels_ = 2;  // PCM format write()/read() speak; hardware is always driven as stereo

  void refillTxHalf(int16_t *dst);
  void drainRxHalf(const int16_t *src);

  // write()/read() family, split out because channels_==1 needs a
  // mono<->stereo conversion pass that channels_==2 (the common case) skips.
  size_t writeStereo(const uint8_t *buffer, size_t size);
  size_t writeMono(const uint8_t *buffer, size_t size);
  size_t readStereo(uint8_t *buffer, size_t size);
  size_t readMono(uint8_t *buffer, size_t size);
  int peekMono();
  // Tries to push a completed-but-stalled mono sample (monoWriteCacheLen_ ==
  // 2) to txRing_. Returns false (and leaves it cached) if there's still no
  // room. No-op returning true if there's nothing pending.
  bool flushPendingMonoWrite();

  // Mono write(): bytes of an in-progress or ring-full-stalled sample that
  // haven't been expanded to a stereo frame and pushed to txRing_ yet.
  // Persists between calls; 0, 1 (partial sample), or 2 (complete sample,
  // stalled because txRing_ had no room) bytes.
  uint8_t monoWriteCache_[2] = {0, 0};
  uint8_t monoWriteCacheLen_ = 0;

  // Mono read(): one already-downmixed sample not yet fully consumed by the
  // caller. Persists between calls; cacheLen_ is 0 or 2, cachePos_ is where
  // within it the next unread byte is.
  uint8_t monoReadCache_[2] = {0, 0};
  uint8_t monoReadCacheLen_ = 0;
  uint8_t monoReadCachePos_ = 0;

  static Audio *active_;
};

}  // namespace stm32f723
