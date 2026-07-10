/**
  ******************************************************************************
  * @file    stm32f723e_discovery_audio_io.cpp
  * @brief   AUDIO_IO_* control-interface functions required by wm8994.c,
  *          implemented with the Arduino Wire library instead of raw STM32
  *          HAL I2C calls. The WM8994 codec sits on I2C1 (SDA=PB9, SCL=PB8),
  *          a different bus than the board's default Arduino-header Wire
  *          (I2C2 on PH5/PH4), so a dedicated TwoWire instance is used.
  ******************************************************************************
  */

#include <Arduino.h>
#include <Wire.h>

static TwoWire audioWire(PB9, PB8);
static bool audioWireBegun = false;

extern "C" {

void AUDIO_IO_Init(void)
{
  if (!audioWireBegun)
  {
    audioWire.begin();
    audioWire.setClock(400000);
    audioWireBegun = true;
  }
}

void AUDIO_IO_DeInit(void)
{
}

void AUDIO_IO_Write(uint8_t Addr, uint16_t Reg, uint16_t Value)
{
  audioWire.beginTransmission((uint8_t)(Addr >> 1));
  audioWire.write((uint8_t)(Reg >> 8));
  audioWire.write((uint8_t)(Reg & 0x00FF));
  audioWire.write((uint8_t)(Value >> 8));
  audioWire.write((uint8_t)(Value & 0x00FF));
  audioWire.endTransmission();
}

uint16_t AUDIO_IO_Read(uint8_t Addr, uint16_t Reg)
{
  uint16_t value = 0;

  audioWire.beginTransmission((uint8_t)(Addr >> 1));
  audioWire.write((uint8_t)(Reg >> 8));
  audioWire.write((uint8_t)(Reg & 0x00FF));
  audioWire.endTransmission(false); /* repeated start, matches HAL_I2C_Mem_Read */

  if (audioWire.requestFrom((uint8_t)(Addr >> 1), (uint8_t)2) == 2)
  {
    uint8_t hi = audioWire.read();
    uint8_t lo = audioWire.read();
    value = ((uint16_t)hi << 8) | lo;
  }

  return value;
}

void AUDIO_IO_Delay(uint32_t Delay)
{
  delay(Delay);
}

} /* extern "C" */
