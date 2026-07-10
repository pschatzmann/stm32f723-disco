#include "Audio.h"
#include <Arduino.h>
#include <new>
#include <string.h>

namespace stm32f723 {

// A minimal single-producer/single-consumer byte ring buffer. Safe without
// locks as long as exactly one side ever calls write() (the producer) and
// the other side ever calls read()/peekByte() (the consumer) -- head_ is
// only ever written by the producer, tail_ only by the consumer, and both
// are naturally-aligned size_t (atomic w.r.t. a single read/write on
// Cortex-M). One slot is always kept empty to disambiguate full vs. empty.
class Audio::RingBuffer {
 public:
  explicit RingBuffer(size_t capacity) : capacity_(capacity ? capacity : 1) {
    buffer_ = new (std::nothrow) uint8_t[capacity_];
  }
  ~RingBuffer() { delete[] buffer_; }

  bool valid() const { return buffer_ != nullptr; }

  size_t availableToRead() const {
    size_t h = head_;
    size_t t = tail_;
    return (h >= t) ? (h - t) : (capacity_ - t + h);
  }
  size_t availableToWrite() const { return capacity_ - 1 - availableToRead(); }

  // Producer side. Returns the number of bytes actually written (less than
  // len if the buffer doesn't have room -- callers decide whether that's a
  // dropped-data condition or a "try again" one).
  size_t write(const uint8_t *src, size_t len) {
    size_t avail = availableToWrite();
    if (len > avail) len = avail;
    size_t h = head_;
    size_t first = capacity_ - h;
    if (first > len) first = len;
    memcpy(buffer_ + h, src, first);
    if (len > first) memcpy(buffer_, src + first, len - first);
    head_ = (h + len) % capacity_;
    return len;
  }

  // Consumer side. Returns the number of bytes actually read.
  size_t read(uint8_t *dst, size_t len) {
    size_t avail = availableToRead();
    if (len > avail) len = avail;
    size_t t = tail_;
    size_t first = capacity_ - t;
    if (first > len) first = len;
    memcpy(dst, buffer_ + t, first);
    if (len > first) memcpy(dst + first, buffer_, len - first);
    tail_ = (t + len) % capacity_;
    return len;
  }

  int peekByte() const { return availableToRead() == 0 ? -1 : buffer_[tail_]; }

 private:
  uint8_t *buffer_;
  size_t capacity_;
  volatile size_t head_ = 0;
  volatile size_t tail_ = 0;
};

Audio *Audio::active_ = nullptr;

Audio::Audio(size_t dmaFrames, size_t txQueueBytes, size_t rxQueueBytes) {
  dmaHalfSamples_ = (dmaFrames ? dmaFrames : 1) * 2;  // stereo
  txDma_ = new (std::nothrow) int16_t[2 * dmaHalfSamples_];
  rxDma_ = new (std::nothrow) int16_t[2 * dmaHalfSamples_];
  txRing_ = new (std::nothrow) RingBuffer(txQueueBytes);
  rxRing_ = new (std::nothrow) RingBuffer(rxQueueBytes);
}

Audio::~Audio() {
  end();
  delete[] txDma_;
  delete[] rxDma_;
  delete txRing_;
  delete rxRing_;
}

bool Audio::begin(uint32_t sampleRate, AudioOutputDevice outputDevice, AudioInputDevice inputDevice,
                         uint8_t volume, uint8_t channels) {
  if (channels != 1 && channels != 2) return false;

  bool wantOut = outputDevice != AudioOutputDevice::None;
  bool wantIn = inputDevice != AudioInputDevice::None;
  if (!wantOut && !wantIn) return false;  // nothing to do

  if (wantOut && (!txDma_ || !txRing_ || !txRing_->valid())) return false;
  if (wantIn && (!rxDma_ || !rxRing_ || !rxRing_->valid())) return false;

  if (wantOut) memset(txDma_, 0, 2 * dmaHalfSamples_ * sizeof(int16_t));
  if (wantIn) memset(rxDma_, 0, 2 * dmaHalfSamples_ * sizeof(int16_t));

  channels_ = channels;
  monoWriteCacheLen_ = 0;
  monoReadCacheLen_ = 0;
  monoReadCachePos_ = 0;

  uint8_t status;
  if (wantOut && wantIn) {
    // Combined init is required (not two single-direction inits) for the
    // codec to come up correctly configured for simultaneous use; it has no
    // volume parameter, so apply the requested volume separately below.
    status = BSP_AUDIO_IN_OUT_Init(static_cast<uint16_t>(inputDevice), static_cast<uint16_t>(outputDevice),
                                    sampleRate, 16, 2);
  } else if (wantOut) {
    status = BSP_AUDIO_OUT_Init(static_cast<uint16_t>(outputDevice), volume, sampleRate);
  } else {
    status = BSP_AUDIO_IN_InitEx(static_cast<uint16_t>(inputDevice), sampleRate, 16, 2);
  }
  if (status != AUDIO_OK) return false;

  if (wantOut && wantIn) BSP_AUDIO_OUT_SetVolume(volume);

  active_ = this;
  outputEnabled_ = wantOut;
  inputEnabled_ = wantIn;

  // BSP_AUDIO_OUT_Play's Size is in BYTES (it internally divides by
  // AUDIODATA_SIZE==2 before handing off to HAL_SAI_Transmit_DMA), whereas
  // BSP_AUDIO_IN_Record's size is already in samples/half-words and is
  // passed straight through to HAL_SAI_Receive_DMA -- the BSP's own doc
  // comment calls this out explicitly ("Be careful that it is not the same
  // unit than BSP_AUDIO_OUT_Play"). Passing a sample count where OUT_Play
  // wants bytes silently configures the DMA for half the intended buffer,
  // so refillTxHalf()'s "second half" writes land outside what's actually
  // being transmitted -- symptom: no audible output.
  if (wantOut &&
      BSP_AUDIO_OUT_Play(reinterpret_cast<uint16_t *>(txDma_), 2 * dmaHalfSamples_ * sizeof(int16_t)) != AUDIO_OK) {
    outputEnabled_ = false;
    return false;
  }
  if (wantIn && BSP_AUDIO_IN_Record(reinterpret_cast<uint16_t *>(rxDma_), 2 * dmaHalfSamples_) != AUDIO_OK) {
    inputEnabled_ = false;
    return false;
  }

  running_ = true;
  return true;
}

void Audio::end() {
  if (!running_) return;
  if (outputEnabled_) BSP_AUDIO_OUT_Stop(CODEC_PDWN_SW);
  if (inputEnabled_) BSP_AUDIO_IN_Stop(0);
  if (active_ == this) active_ = nullptr;
  outputEnabled_ = false;
  inputEnabled_ = false;
  running_ = false;
}

void Audio::refillTxHalf(int16_t *dst) {
  size_t bytesNeeded = dmaHalfSamples_ * sizeof(int16_t);
  size_t got = txRing_->read(reinterpret_cast<uint8_t *>(dst), bytesNeeded);
  if (got < bytesNeeded) {
    // Underrun: fill the rest of this half with silence instead of leaving
    // stale samples from a previous cycle.
    memset(reinterpret_cast<uint8_t *>(dst) + got, 0, bytesNeeded - got);
  }
}

void Audio::drainRxHalf(const int16_t *src) {
  size_t bytes = dmaHalfSamples_ * sizeof(int16_t);
  rxRing_->write(reinterpret_cast<const uint8_t *>(src), bytes);  // short write on overrun: newest audio is dropped
}

void Audio::_onOutHalfTransfer() {
  if (active_) active_->refillTxHalf(active_->txDma_);
}
void Audio::_onOutTransferComplete() {
  if (active_) active_->refillTxHalf(active_->txDma_ + active_->dmaHalfSamples_);
}
void Audio::_onInHalfTransfer() {
  if (active_) active_->drainRxHalf(active_->rxDma_);
}
void Audio::_onInTransferComplete() {
  if (active_) active_->drainRxHalf(active_->rxDma_ + active_->dmaHalfSamples_);
}

// ---- Print ----

size_t Audio::write(uint8_t byte) { return write(&byte, 1); }

size_t Audio::write(const uint8_t *buffer, size_t size) {
  if (!txRing_ || !outputEnabled_) return 0;
  return channels_ == 1 ? writeMono(buffer, size) : writeStereo(buffer, size);
}

// Retries in a busy-wait (the ISR that drains txRing_ runs independently and
// preempts this loop, same as flush() already relies on) until either the
// whole buffer is accepted or setTimeout() elapses since this call started,
// so a caller handing over a chunk bigger than what's free *right now* (a
// decoder's whole decoded frame, say) doesn't need to notice a short write
// and retry it themselves -- that's the usual way this kind of buffer
// silently drops data when the producer doesn't check write()'s return
// value (many don't, matching Print::write()'s classic "write blocks"
// expectation, e.g. HardwareSerial::write()).
size_t Audio::writeStereo(const uint8_t *buffer, size_t size) {
  size_t written = 0;
  unsigned long start = millis();
  while (written < size) {
    written += txRing_->write(buffer + written, size - written);
    if (written >= size) break;
    if (millis() - start >= getTimeout()) break;
  }
  return written;
}

// Expands each mono int16 sample to an L=R stereo frame before pushing it to
// txRing_. monoWriteCache_ holds a byte of an in-progress sample, or (if
// txRing_ had no room last time) a complete sample still waiting to be
// pushed -- checked/flushed first on every call, including this one, before
// any new input is accepted, so a stall never silently drops a sample.
bool Audio::flushPendingMonoWrite() {
  if (monoWriteCacheLen_ != 2) return true;
  int16_t sample;
  memcpy(&sample, monoWriteCache_, sizeof(sample));
  int16_t frame[2] = {sample, sample};
  if (txRing_->availableToWrite() < sizeof(frame)) return false;
  txRing_->write(reinterpret_cast<uint8_t *>(frame), sizeof(frame));
  monoWriteCacheLen_ = 0;
  return true;
}

// Same bounded-retry rationale as writeStereo() above.
size_t Audio::writeMono(const uint8_t *buffer, size_t size) {
  size_t consumed = 0;
  unsigned long start = millis();
  while (true) {
    if (!flushPendingMonoWrite()) {
      if (millis() - start >= getTimeout()) break;
      continue;
    }
    if (consumed >= size) break;
    monoWriteCache_[monoWriteCacheLen_++] = buffer[consumed++];
  }
  return consumed;
}

int Audio::availableForWrite() {
  if (!txRing_ || !outputEnabled_) return 0;
  size_t stereoBytesFree = txRing_->availableToWrite();
  if (channels_ == 1) {
    // Each mono sample needs a 4-byte stereo frame's worth of room; account
    // for a pending cached sample already "spoken for" against that room.
    int pending = (monoWriteCacheLen_ == 2) ? 0 : monoWriteCacheLen_;  // bytes of a sample not yet complete
    return static_cast<int>((stereoBytesFree / 4) * 2) + pending;
  }
  return static_cast<int>(stereoBytesFree);
}

void Audio::flush() {
  if (!txRing_ || !outputEnabled_) return;
  while (txRing_->availableToRead() > 0 || monoWriteCacheLen_ == 2) {
    // Spin until the ISR has drained the queue into the DMA hardware. If a
    // completed mono sample is stuck in the cache (txRing_ was full), retry
    // pushing it now that draining may have freed up room.
    if (monoWriteCacheLen_ == 2) flushPendingMonoWrite();
  }
}

// ---- Stream ----

int Audio::available() {
  if (!rxRing_ || !inputEnabled_) return 0;
  if (channels_ == 1) {
    int pending = monoReadCacheLen_ - monoReadCachePos_;
    return static_cast<int>((rxRing_->availableToRead() / 4) * 2) + pending;
  }
  return static_cast<int>(rxRing_->availableToRead());
}

int Audio::read() {
  if (!rxRing_ || !inputEnabled_) return -1;
  uint8_t b;
  size_t got = channels_ == 1 ? readMono(&b, 1) : readStereo(&b, 1);
  return got == 1 ? b : -1;
}

int Audio::peek() {
  if (!rxRing_ || !inputEnabled_) return -1;
  return channels_ == 1 ? peekMono() : rxRing_->peekByte();
}

int Audio::peekMono() {
  if (monoReadCacheLen_ == monoReadCachePos_) {
    uint8_t frame[4];
    if (rxRing_->availableToRead() < sizeof(frame)) return -1;
    rxRing_->read(frame, sizeof(frame));
    int16_t l, r;
    memcpy(&l, frame, sizeof(l));
    memcpy(&r, frame + 2, sizeof(r));
    int16_t mono = static_cast<int16_t>((static_cast<int32_t>(l) + static_cast<int32_t>(r)) / 2);
    memcpy(monoReadCache_, &mono, sizeof(mono));
    monoReadCacheLen_ = 2;
    monoReadCachePos_ = 0;
  }
  return monoReadCache_[monoReadCachePos_];
}

size_t Audio::readStereo(uint8_t *buffer, size_t size) { return rxRing_->read(buffer, size); }

// Downmixes each captured L/R stereo frame to one averaged mono sample.
// monoReadCache_ holds an already-downmixed sample not yet fully consumed
// by the caller, so a read() for fewer bytes than a full sample (or an odd
// byte count) doesn't discard the remainder.
size_t Audio::readMono(uint8_t *dst, size_t size) {
  size_t produced = 0;
  while (produced < size) {
    if (peekMono() < 0) break;  // populates the cache if empty; -1 if not enough captured data yet
    dst[produced++] = monoReadCache_[monoReadCachePos_++];
  }
  return produced;
}

size_t Audio::readBytes(char *buffer, size_t length) {
  if (!rxRing_ || !inputEnabled_) return 0;
  size_t got = 0;
  unsigned long start = millis();
  while (got < length) {
    size_t chunk = channels_ == 1 ? readMono(reinterpret_cast<uint8_t *>(buffer) + got, length - got)
                                   : readStereo(reinterpret_cast<uint8_t *>(buffer) + got, length - got);
    got += chunk;
    if (got >= length) break;
    if (millis() - start >= getTimeout()) break;
  }
  return got;
}

// ---- Codec controls ----

// setVolume()/setMute() go through the codec driver directly (audio_drv),
// which any of the three init paths in begin() sets up, so these are safe
// regardless of which direction(s) are enabled -- they just won't have an
// audible effect if output isn't.
bool Audio::setVolume(uint8_t volume) { return BSP_AUDIO_OUT_SetVolume(volume) == AUDIO_OK; }
bool Audio::setMute(bool mute) { return BSP_AUDIO_OUT_SetMute(mute ? AUDIO_MUTE_ON : AUDIO_MUTE_OFF) == AUDIO_OK; }

// pause()/resume()/stop() touch the per-direction SAI DMA handles directly
// (haudio_out_sai/haudio_in_sai), which are only valid for a direction that
// was actually begin()'d -- so, unlike setVolume()/setMute(), these must be
// guarded per direction rather than called unconditionally.
bool Audio::pause() {
  bool outOk = !outputEnabled_ || BSP_AUDIO_OUT_Pause() == AUDIO_OK;
  bool inOk = !inputEnabled_ || BSP_AUDIO_IN_Pause() == AUDIO_OK;
  return (outputEnabled_ || inputEnabled_) && outOk && inOk;
}
bool Audio::resume() {
  bool outOk = !outputEnabled_ || BSP_AUDIO_OUT_Resume() == AUDIO_OK;
  bool inOk = !inputEnabled_ || BSP_AUDIO_IN_Resume() == AUDIO_OK;
  return (outputEnabled_ || inputEnabled_) && outOk && inOk;
}

bool Audio::stop(CodecPowerDown option) {
  bool outOk = !outputEnabled_ || BSP_AUDIO_OUT_Stop(static_cast<uint32_t>(option)) == AUDIO_OK;
  bool inOk = !inputEnabled_ || BSP_AUDIO_IN_Stop(0) == AUDIO_OK;
  bool ok = (outputEnabled_ || inputEnabled_) && outOk && inOk;
  outputEnabled_ = false;
  inputEnabled_ = false;
  running_ = false;
  return ok;
}

}  // namespace stm32f723

// Bridges the BSP's __weak C DMA callbacks (ISR context) to Audio.
extern "C" {

void BSP_AUDIO_OUT_HalfTransfer_CallBack(void) { stm32f723::Audio::_onOutHalfTransfer(); }
void BSP_AUDIO_OUT_TransferComplete_CallBack(void) { stm32f723::Audio::_onOutTransferComplete(); }
void BSP_AUDIO_OUT_Error_CallBack(void) {}

void BSP_AUDIO_IN_HalfTransfer_CallBack(void) { stm32f723::Audio::_onInHalfTransfer(); }
void BSP_AUDIO_IN_TransferComplete_CallBack(void) { stm32f723::Audio::_onInTransferComplete(); }
void BSP_AUDIO_IN_Error_CallBack(void) {}

}  // extern "C"
