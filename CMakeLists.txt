cmake_minimum_required(VERSION 3.16)

# set the project name
project(stm32723_disco)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_C_STANDARD 17)

file(GLOB_RECURSE SRC_LIST_CPP CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/src/*.cpp")
file(GLOB_RECURSE SRC_LIST_C CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/src/*.c")

# define library
add_library(stm32723_disco ${SRC_LIST_CPP} ${SRC_LIST_C})

# define location for header files -- every nested BSP/vendor header is
# reached via a relative #include rooted at src/ (e.g.
# "Drivers/BSP/32F723EDISCOVERY/...") from the top-level wrapper headers, so
# a single public include dir is enough, matching how the Arduino IDE/
# arduino-cli build this library.
target_include_directories(stm32723_disco PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)

# ---------------------------------------------------------------------------
# Unlike most Arduino libraries, this one isn't self-contained: it wraps
# STMicroelectronics' STM32Cube BSP for the STM32F723E-Discovery board and
# needs the STM32duino (STMicroelectronics:stm32 / Arduino_Core_STM32)
# Arduino core's headers to compile at all -- Arduino.h, Stream.h, the
# STM32F7xx HAL, CMSIS, and this board's variant.h. None of that is vendored
# here, and there's no single conventional CMake target name for it across
# projects, so it can't be discovered automatically.
#
# If your own CMake project already exposes the STM32duino core as a
# target, just link it in and skip everything below:
#
#   target_link_libraries(stm32723_disco PUBLIC your_stm32duino_core_target)
#
# Otherwise, set STM32_CORE_INSTALL_DIR (and, for building rather than just
# indexing, STM32_TOOLS_DIR) to reconstruct the include paths and defines
# arduino-cli itself uses, e.g. from an Arduino IDE Boards Manager install:
#
#   -DSTM32_CORE_INSTALL_DIR=$HOME/.arduino15/packages/STMicroelectronics/hardware/stm32/2.12.0
#   -DSTM32_TOOLS_DIR=$HOME/.arduino15/packages/STMicroelectronics/tools
#
# This target is always built for the STM32F723E-Discovery specifically
# (pnum=DISCO_F723IE); it isn't parameterized for other STM32 boards/parts.
# ---------------------------------------------------------------------------
if(STM32_CORE_INSTALL_DIR)
  set(STM32723_DISCO_VARIANT_DIR
      "${STM32_CORE_INSTALL_DIR}/variants/STM32F7xx/F723I(C-E)(K-T)_F730I8K_F733IE(K-T)")

  target_include_directories(stm32723_disco PUBLIC
    "${STM32_CORE_INSTALL_DIR}/cores/arduino"
    "${STM32_CORE_INSTALL_DIR}/cores/arduino/stm32"
    "${STM32_CORE_INSTALL_DIR}/libraries/SrcWrapper/inc"
    "${STM32_CORE_INSTALL_DIR}/libraries/SrcWrapper/inc/LL"
    "${STM32_CORE_INSTALL_DIR}/libraries/SrcWrapper/src"
    "${STM32_CORE_INSTALL_DIR}/system/Drivers/STM32F7xx_HAL_Driver/Inc"
    "${STM32_CORE_INSTALL_DIR}/system/Drivers/STM32F7xx_HAL_Driver/Src"
    "${STM32_CORE_INSTALL_DIR}/system/STM32F7xx"
    "${STM32_CORE_INSTALL_DIR}/system/Drivers/CMSIS/Device/ST/STM32F7xx/Include"
    "${STM32_CORE_INSTALL_DIR}/system/Drivers/CMSIS/Device/ST/STM32F7xx/Source/Templates/gcc"
    "${STM32723_DISCO_VARIANT_DIR}"
  )

  target_compile_definitions(stm32723_disco PUBLIC
    STM32F7xx
    STM32F723xx
    ARDUINO_ARCH_STM32
    ARDUINO_DISCO_F723IE
    USE_HAL_DRIVER
    USE_FULL_LL_DRIVER
    HAL_UART_MODULE_ENABLED
    BOARD_NAME="DISCO_F723IE"
    VARIANT_H="variant_DISCO_F723IE.h"
  )

  if(STM32_TOOLS_DIR)
    file(GLOB STM32723_DISCO_CMSIS_DIR "${STM32_TOOLS_DIR}/CMSIS/*/CMSIS/Core/Include")
    file(GLOB STM32723_DISCO_CMSIS_DSP_INC "${STM32_TOOLS_DIR}/CMSIS_DSP/*/Include")
    file(GLOB STM32723_DISCO_CMSIS_DSP_PRIV "${STM32_TOOLS_DIR}/CMSIS_DSP/*/PrivateInclude")
    target_include_directories(stm32723_disco PUBLIC
      ${STM32723_DISCO_CMSIS_DIR}
      ${STM32723_DISCO_CMSIS_DSP_INC}
      ${STM32723_DISCO_CMSIS_DSP_PRIV}
    )
  else()
    message(WARNING "stm32723_disco: STM32_CORE_INSTALL_DIR is set but STM32_TOOLS_DIR "
                     "isn't -- CMSIS headers won't be found. Set STM32_TOOLS_DIR to "
                     "<Arduino15>/packages/STMicroelectronics/tools.")
  endif()

  target_compile_options(stm32723_disco PUBLIC
    -mcpu=cortex-m7 -mfpu=fpv5-sp-d16 -mfloat-abi=hard -mthumb
  )
else()
  message(STATUS "stm32723_disco: STM32_CORE_INSTALL_DIR not set -- this target will "
                  "configure, but won't compile until the STM32duino core's headers "
                  "(Arduino.h, HAL, CMSIS, variant.h) are made available to it, either "
                  "by setting STM32_CORE_INSTALL_DIR or by linking your own core target.")
endif()
