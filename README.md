# STM32F723E-Discovery Arduino Library

[![Arduino Library](https://img.shields.io/badge/Arduino-Library-blue.svg)](https://www.arduino.cc/reference/en/libraries/)
[![License: BSD-3-Clause](https://img.shields.io/badge/License-BSD--3--Clause-green.svg)](LICENSE)


High-level, Arduino-style C++ API for the [STM32F723E-Discovery](https://www.st.com/en/evaluation-tools/32f723ediscovery.html)
board, built on top of the official STMicroelectronics STM32Cube BSP drivers.

One class per board topic, all in the `stm32f723` namespace:

| Class | Header | Covers |
|---|---|---|
| `LCD` | `LCD.h` | 240x240 ST7789H2 TFT panel |
| `TouchScreen` | `TouchScreen.h` | FT6x06/FT3x67 capacitive touch |
| `Audio` | `Audio.h` | WM8994 codec (headphone/speaker + mic/line-in), as an Arduino `Stream` |
| `QSPIFlash` | `QSPIFlash.h` | External MX25L512 QSPI NOR flash — 64 MB |
| `PSRAM` | `PSRAM.h` | External PSRAM over FMC — 512 KB |

Include `STM32F723Discovery.h` to pull in all of them at once; it also brings
the `stm32f723` namespace into scope (`using namespace stm32f723;`) so a
sketch can just write e.g. `LCD lcd;` without qualifying it. Including one of
the individual headers directly instead requires qualifying with
`stm32f723::` (or adding your own `using namespace stm32f723;`).

- [LCD](#lcd)
- [Touch Screen](#touch-screen)
- [Audio](#audio)
- [QSPI Flash](#qspi-flash)
- [PSRAM](#psram)
- [LEDs & Button](#leds--button)
- [WiFi](#wifi)
- [AudioTools & USB Audio (UAC2)](#audiotools--usb-audio-uac2)
- [Requirements](#requirements)
- [Layout](#layout)
- [Examples](#examples)

## LCD

`LCD` wraps the ST7789H2 driver for the board's 240x240 TFT panel: `begin()`,
then text (`print()`/`printLine()`), basic shapes (`drawRect()`/
`fillCircle()`/`drawLine()`/...), pixel access, and bitmap/RGB image
blitting. Colors are RGB565 (see the `LCD_COLOR_*` constants). See the
`LCD_HelloWorld` example.

## Touch Screen

`TouchScreen` wraps the FT6x06/FT3x67 capacitive touch controller
(auto-detected by `begin()`). `read()` returns a `TouchState` — up to two
simultaneous touch points, each with `.touched()` and `.primary()`
convenience accessors. `sizeX`/`sizeY` passed to `begin()` should match the
LCD resolution you're using for coordinate scaling. See the
`LCD_TouchScreen_Basic` example.

## Audio

`Audio` is a full-duplex Arduino `Stream`/`Print` over the WM8994 codec:
`write()` queues raw interleaved 16-bit PCM for playback (headphone/
speaker), while `available()`/`read()`/`readBytes()` pull captured PCM from
the mic/line-in — both directions at once, since it's one Stream over one
full-duplex codec:

```cpp
Audio audio;
audio.begin();  // 48kHz, headphone out, both digital mics in, by default
audio.write(pcmBuffer, byteCount);   // playback
int n = audio.available();           // recording
audio.readBytes(pcmBuffer, n);
```

Internally, two fixed hardware DMA buffers are looped continuously by the
SAI/DMA hardware; ISR callbacks refill/drain them from two software ring
buffers that `write()`/`read()` actually talk to, decoupling your sketch's
timing from the hardware's fixed DMA cadence — on playback underrun, silence
is output instead of stale audio; on record overrun, the newest captured
audio is dropped instead of corrupting unread data. `write()`/`read()`/
`readBytes()` all block up to `setTimeout()` (1000ms by default) to move the
*full* requested length, per the usual `Stream` contract — so handing over a
whole decoded frame per call (an MP3 decoder's 1152-sample/4608-byte frames,
say) doesn't require checking the return value and retrying a short write
yourself, as long as that frame is smaller than the ring buffer and
`setTimeout()` is generous enough for the ring to actually drain that much
audio in real time. They return fewer bytes than requested only if
`setTimeout()` elapses first (nothing draining the ring — e.g. paused, or
DMA otherwise stalled) or the given direction isn't `begin()`'d. If you'd
rather never block (e.g. generating audio in `loop()` and doing other work
in between), check `availableForWrite()`/`available()` first and only
`write()`/`read()` when there's room — `Audio_Playback` does exactly this.
Being a `Stream`, an `Audio` also works anywhere a library expects a generic
`Stream&`/`Print&`. Only one `Audio` should be `begin()`'d at a time —
there's a single physical codec on the board. See the `Audio_Playback`
(write-only) and `Audio_Passthrough` (full-duplex mic→speaker loopback)
examples.

### Record-only / playback-only

`begin()` doesn't have to be full duplex: pass `AudioOutputDevice::None` for
a record-only stream, or `AudioInputDevice::None` for a playback-only one
(passing `None` for both fails — there'd be nothing to do). Whichever
direction is disabled this way has no DMA/SAI stream started for it at all,
and its Stream side reports empty rather than silently doing nothing: for a
record-only stream, `write()`/`availableForWrite()` always report no
space/0 bytes written; for a playback-only stream, `available()`/`read()`/
`readBytes()` always report no data. `isOutputEnabled()`/`isInputEnabled()`
reflect which direction(s) are actually active.

```cpp
Audio mic;
mic.begin(BSP_AUDIO_FREQUENCY_48K, AudioOutputDevice::None);  // record-only

Audio speaker;
speaker.begin(BSP_AUDIO_FREQUENCY_48K, AudioOutputDevice::Headphone, AudioInputDevice::None);  // playback-only
```

### Mono vs. stereo

`begin()` also takes a `channels` argument (2 by default). The hardware
itself — SAI framing, WM8994 codec routing — is always driven as stereo;
`channels=1` doesn't reconfigure any of that, it adds a software conversion
layer purely in `write()`/`read()`: each mono sample you `write()` is
duplicated to L+R before it reaches the codec, and each captured L+R pair is
averaged down to one sample before it reaches `read()`. `availableForWrite()`/
`available()` report byte counts in mono terms too, so it's fully
transparent either way — half the bytes to move for the same duration of
audio, at the cost of a duplicated (not true stereo) playback signal and an
averaged-down (not true L/R) capture. `channels()` reports what was passed to
`begin()`; `begin()` returns `false` if given anything other than 1 or 2. See
the `Audio_Mono` example.

### Buffer sizing and sample rate

`Audio`'s constructor takes `dmaFrames`/`txQueueBytes`/`rxQueueBytes` to
size the DMA half-buffer and software ring buffers (defaults: 1024 frames,
16 KB each — about 85ms of slack at 48kHz stereo). The higher the sample
rate, the faster that fixed byte budget drains, so the same buffer sizes
give proportionally less headroom against jitter at 44.1/48kHz than at
lower rates — if you hear clean audio at 32kHz but glitches at 44.1/48kHz,
that's the usual signature of underrun, not a sample-rate-specific bug. The
biggest lever is usually **how you call `write()`**, not buffer size: write
a batch of samples (e.g. 128 frames) per call rather than one frame at a
time — `Audio_Playback` does this deliberately, since one `write()` call per
4-byte stereo frame pays per-call overhead for almost no payload at 48000
calls/sec, which is what actually starves the queue. Raise the constructor's
buffer sizes further only if batching writes isn't enough.

If you're generating a tone (or anything else CPU-bound) to feed `write()`,
also watch what you're computing per sample. `Audio_Playback` originally
called `sinf()` once per sample, which is fine at low sample rates but can
become the actual bottleneck right around 44.1-48kHz: this core's FPU is
single-precision-only, and if the C library's `sinf()` promotes to double
internally (common, for accuracy), every call pays for software-emulated
double-precision math. The example now precomputes a one-cycle sine table
in `setup()` and walks it with a fixed-point phase accumulator (classic DDS
synthesis) instead — the hot loop is then just an integer add/shift/lookup
per sample, no floating point at all. Worth doing the same for any
generated (rather than pre-recorded) audio content.

## QSPI Flash

The external QSPI NOR flash (MX25L512) is **64 MB** (`MX25L512_FLASH_SIZE`,
`0x4000000`), organized as 16384 erase sub-sectors of 4 KB
(`MX25L512_SUBSECTOR_SIZE`, the unit `eraseBlock()` operates on) and 262144
program pages of 256 bytes (`MX25L512_PAGE_SIZE`) — `getInfo()` returns all
of these at runtime as a `QSPIFlashInfo`. `QSPIFlash` covers `begin()`,
`read()`/`write()`, `eraseBlock()`/`eraseChip()`, and `waitUntilReady()`.
See the `QSPIFlash_ReadWrite` example.

`QSPIFlash` also supports memory-mapped mode: `enableMemoryMappedMode()`
switches the QSPI peripheral so flash contents become directly readable as
ordinary memory at `QSPIFlash::mappedAddress()` (`QSPI_BASE`, `0x90000000`),
instead of through `read()`. While memory-mapped, `read()`/`write()`/
`eraseBlock()`/`eraseChip()` won't work — call `disableMemoryMappedMode()`
first to return to indirect mode (`isMemoryMapped()` reports the current
state). See the `QSPIFlash_MemoryMapped` example.

## PSRAM

The board's external PSRAM is **512 KB** (`PSRAM_DEVICE_SIZE`, `0x80000`),
mapped over FMC at `PSRAM_DEVICE_ADDR` (`0x60000000`). That's the total pool
size for `PSRAM::read()`/`write()` addresses, for `ps_malloc()` and friends
below, and for `PsramAllocator`-backed STL containers — it's shared by all
three, since they all draw from the same underlying region. See the
`PSRAM_ReadWrite` example for direct `read()`/`write()`.

### Heap allocator functions

`PSRAM.h` also declares four free (non-namespaced) heap-allocator functions
over the external PSRAM, matching ESP32's naming so ESP32 sketches that
manage PSRAM this way port unchanged: `ps_malloc(size)`, `ps_calloc(n, size)`,
`ps_realloc(ptr, size)`, `ps_free(ptr)`, plus `is_psram(ptr)` to check whether
a pointer falls inside the PSRAM's mapped range. They're backed by a simple
first-fit free-list allocator over the whole 512 KB `PSRAM_DEVICE_SIZE`
region (minus a small per-allocation header, so usable space is a bit under
512 KB in practice) and initialize the FMC controller lazily on first use —
no `PSRAM::begin()` needed. `ps_free()`/`ps_realloc()` check `is_psram()`
before touching a pointer, so passing them a regular heap or stack pointer is
a safe no-op (`ps_realloc`) or refusal (`ps_free`) instead of memory
corruption. Not interrupt-safe. See the `PSRAM_Malloc` example.

### C++ allocator for STL containers

`PSRAMAllocator.h` adds `stm32f723::PsramAllocator<T>`, a
std::allocator-compatible C++ allocator built on the same `ps_malloc()`/
`ps_free()` pool, for backing STL containers with PSRAM:

```cpp
std::vector<int, PsramAllocator<int>> v;
using PsramString = std::basic_string<char, std::char_traits<char>, PsramAllocator<char>>;
```

Arduino/STM32duino builds compile with C++ exceptions disabled by default,
so `allocate()` can't throw `std::bad_alloc` on failure as the standard
normally expects — it instead prints an error over `Serial` and halts
(rather than silently handing a container a null pointer it would then
dereference). If your build does have exceptions enabled, it throws
`std::bad_alloc` as usual. See the `PSRAM_Allocator` example.

## LEDs & Button

There's intentionally no wrapper class for the LEDs/USER button: the
STM32duino DISCO_F723IE variant already defines `LED_RED`, `LED_GREEN` and
`USER_BTN` as ordinary digital pins, so plain `pinMode()`/`digitalWrite()`/
`digitalRead()` is the right tool — see the `Blink` example.

## WiFi

The board has a socket for an ESP-01 module, wired as a plain UART AT-firmware
device (ESP8266/ESP32-style AT commands) — not SPI like the Inventek
ISM43362 used for WiFi on some other ST Discovery boards. There's no
`stm32f723` wrapper class for it: unlike the topics above, it isn't part of
the STMicroelectronics BSP this library wraps, so the `ESP01_wifi` example
talks to it directly with a `HardwareSerial` plus a third-party AT-command
library instead.

Wiring (fixed by the board, not configurable):

| Signal | Pin | Purpose |
|---|---|---|
| UART5 RX | PD2 | ← module TX |
| UART5 TX | PC12 | → module RX |
| WIFI_CH_PD | PD3 | module chip-enable |
| WIFI_GPIO0 | PG13 | boot mode select (HIGH = normal run) |
| WIFI_GPIO2 | PD6 | boot mode select (HIGH = normal run) |
| WIFI_RST | PG14 | module reset |

Requires the [WiFiEspAT](https://github.com/jandrassy/WiFiEspAT) library
(install separately via Library Manager — it's not a dependency of this
library itself, only of the example). It drives the module over that UART
and exposes the standard Arduino `WiFi`/`WiFiClient` API, so `WiFiClient` is
a real `Client` and drops into anything that takes a `Client&` (`HttpClient`,
`PubSubClient`/MQTT, etc.) — the example demonstrates this with a plain HTTP
GET.

The module needs AT firmware that supports `AT+CIPRECVMODE`, which
WiFiEspAT's read path requires unconditionally; some ESP-01 modules ship
with older AT firmware that lacks it, in which case `WiFi.init()` fails even
though the module responds to raw AT commands. If you hit that, the fix is
to reflash the module with AT firmware that includes `CIPRECVMODE` support
(e.g. via `esptool.py` and a firmware build for your module's flash size) —
this needs the module's UART wired directly to a USB-serial adapter (or a
passthrough sketch bridging `Serial`↔the module's UART on this board) while
it's held in flashing mode (`WIFI_GPIO0`/`WIFI_GPIO2` low at reset), rather
than anything this library provides.

## AudioTools & USB Audio (UAC2)

`Audio` is a standard Arduino `Stream`/`Print`, so it plugs directly into
[arduino-audio-tools](https://github.com/pschatzmann/arduino-audio-tools) as
either an input or output node in an audio pipeline — `StreamCopy` it
to/from a decoder, encoder, resampler, effect, or another stream, the same
way you'd wire in an I2S stream or any other AudioTools source/sink. This is
a natural fit for the MP3-frame `write()` pattern described above: point a
decoder's output stream at an `Audio` instance and let AudioTools drive the
copying.

The STM32F723 has a USB OTG_HS peripheral with a built-in high-speed PHY (no
external ULPI chip needed), and this board exposes it — so it supports USB
Audio Class 2.0 (UAC2), letting it act as a USB audio interface (e.g. show
up as a sound card to a PC). Combine
[Adafruit TinyUSB](https://github.com/adafruit/Adafruit_TinyUSB_Arduino)'s
UAC2 support with AudioTools to bridge USB audio in/out to this library's
`Audio` class (or straight to the codec). Neither TinyUSB nor AudioTools are
dependencies of this library — they're separate libraries you'd add
alongside it for that use case.

## Requirements

- The [STM32duino core](https://github.com/stm32duino/Arduino_Core_STM32)
  (`STMicroelectronics:stm32` in Boards Manager, tested against 2.12.0).
- Board: **Discovery** → **STM32F723E-DISCOVERY**
  (FQBN `STMicroelectronics:stm32:Disco:pnum=DISCO_F723IE`). STM32duino ships
  a dedicated variant for this board (`variant_DISCO_F723IE.h`); this library
  and all its examples are compiled against that exact target, not a generic
  F723 part.
- This library enables two extra HAL modules the STM32duino core doesn't turn
  on by default (`HAL_SRAM_MODULE_ENABLED` for PSRAM, `HAL_QSPI_MODULE_ENABLED`
  for the external flash) via `src/hal_conf_extra.h`, which the core picks up
  automatically.
- The DISCO_F723IE variant defines `LED_RED`/`LED_GREEN` as Arduino pin-number
  macros (`PA7`/`PB1`, for `digitalWrite()`). The vendored BSP header
  (`stm32f723e_discovery.h`, pulled in transitively by `LCD.h`/`Audio.h`)
  declares identically-named enum constants for its own internal LED enum. To
  avoid that collision, it `#undef`s the Arduino macros right before
  declaring its enum — this only affects that one header's internal
  `Led_TypeDef`, not the `LED_RED`/`LED_GREEN` pins you use in your sketch.

## Layout

```
src/
  STM32F723Discovery.h      <- umbrella header (start here)
  LCD.h / TouchScreen.h / Audio.h(.cpp) / QSPIFlash.h / PSRAM.h(.cpp) / PSRAMAllocator.h
                             <- the Arduino-facing C++ API, namespace stm32f723
  hal_conf_extra.h          <- extra HAL module enables (picked up automatically)
  Drivers/BSP/32F723EDISCOVERY/  <- STMicroelectronics BSP C driver (board layer)
  Drivers/BSP/Components/        <- vendored chip drivers (ST7789H2, FT6x06,
                                     FT3x67, WM8994, MX25L512) + legacy Common
                                     interface headers they depend on
  Utilities/Fonts/               <- STM32Cube bitmap fonts used by the LCD driver
```

Everything is BSD-3-Clause, from two copyright holders (see `LICENSE` for
the exact split): `Drivers/`/`Utilities/` are unmodified STMicroelectronics
code (© STMicroelectronics), pinned to the driver versions the original
32F723EDISCOVERY BSP was written against (the `bspv1`/`bspv2` branches of
the individual component repos, which use the classic `TS_DrvTypeDef`/
`LCD_DrvTypeDef`/`AUDIO_DrvTypeDef` interface rather than the newer
common-interface refactor); everything directly under `src/` — the Arduino
C++ API — is original work (© Phil Schatzmann).

## Examples

- `Blink` — toggle an LED, read the USER button (standard Arduino API, no
  library classes involved).
- `LCD_HelloWorld` — text and shapes on the TFT.
- `LCD_TouchScreen_Basic` — draw under your finger.
- `Audio_Playback` — sine tone out the headphone jack via `Audio::write()`.
- `Audio_Passthrough` — live mic → headphone loopback, full duplex, stereo.
- `Audio_Mono` — live mic → headphone loopback using `begin(..., channels=1)`.
- `QSPIFlash_ReadWrite` — erase/write/read the external NOR flash.
- `QSPIFlash_MemoryMapped` — read the external NOR flash as ordinary memory.
- `PSRAM_ReadWrite` — write/read external PSRAM via `PSRAM::read()`/`write()`.
- `PSRAM_Malloc` — manage PSRAM with `ps_malloc()`/`ps_calloc()`/`ps_realloc()`/`ps_free()`.
- `PSRAM_Allocator` — back a `std::vector`/`std::string` with PSRAM via `PsramAllocator<T>`.
- `ESP01_wifi` — connect to WiFi and do an HTTP GET via the onboard ESP-01 socket (see [WiFi](#wifi) above; requires the separate WiFiEspAT library).

All examples (and the library itself) have been verified to compile and link
with `arduino-cli` against `STMicroelectronics:stm32` 2.12.0 (`ESP01_wifi`
additionally needs the WiFiEspAT library installed), board
`STMicroelectronics:stm32:Disco:pnum=DISCO_F723IE`.
