# CMake

Besides the Arduino IDE/`arduino-cli`, this library can be built as a plain
CMake library — `CMakeLists.txt` at the repo root defines a `stm32723_disco`
static library target, globbing all sources under `src/` and exposing `src/`
as its public include directory (the same single-include-root layout the
Arduino build uses, since every nested BSP header is reached via a relative
path from there).

Unlike most Arduino libraries, this one isn't self-contained: the vendored
STM32Cube BSP needs the STM32duino core's `Arduino.h`, `Stream.h`, STM32F7xx
HAL, CMSIS, and this board's `variant.h` to compile, none of which live in
this repo. If your own CMake project already exposes the STM32duino core as
a target, just link it in:

```cmake
add_subdirectory(path/to/stm32723-disco)
target_link_libraries(your_app PRIVATE stm32723_disco your_stm32duino_core_target)
```

Otherwise, point `STM32_CORE_INSTALL_DIR` and `STM32_TOOLS_DIR` at an
Arduino IDE Boards Manager install and `CMakeLists.txt` reconstructs the
same include paths and defines `arduino-cli` itself uses:

```sh
cmake -S . -B build \
  -DCMAKE_TOOLCHAIN_FILE=/path/to/an/arm-none-eabi-gcc-toolchain.cmake \
  -DSTM32_CORE_INSTALL_DIR=$HOME/.arduino15/packages/STMicroelectronics/hardware/stm32/2.12.0 \
  -DSTM32_TOOLS_DIR=$HOME/.arduino15/packages/STMicroelectronics/tools
cmake --build build
```

This target is always configured for the STM32F723E-Discovery specifically
(`pnum=DISCO_F723IE`); it isn't parameterized for other STM32 boards. Without
either `STM32_CORE_INSTALL_DIR` or a linked-in core target, the target still
*configures* (so `add_subdirectory()` from a larger project won't fail at
CMake-generation time), but won't compile until one of those is provided.
Verified end-to-end with the real `arm-none-eabi-gcc`/`g++` cross toolchain
and a local Boards Manager install: all sources compile and link into
`libstm32723_disco.a`.
