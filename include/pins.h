#pragma once

#include <stdint.h>

// MuseLab nanoESP32-C6 v1.0 (CH343 USB) + external GC9A01 + SD module, see docs/board.md
constexpr int8_t kPinLcdSclk = 22;  // J6-8
constexpr int8_t kPinLcdMosi = 21;  // J6-9
constexpr int8_t kPinLcdMiso = 5;  // J1-5, shared with SD
constexpr int8_t kPinLcdDc = 20;  // J6-10; LCD on header J6, VCC from J1-2 (J6 has no 3V3)
constexpr int8_t kPinLcdCs = 19;  // J6-11
constexpr int8_t kPinLcdRst = 18;  // J6-12

// GY-PCM5102A I2S DAC (header pins; not strapping/USB, no conflict with LCD/SD/LED)
constexpr int8_t kPinI2sBck = 1;
constexpr int8_t kPinI2sLck = 2;
constexpr int8_t kPinI2sDin = 3;

// External microSD module (SPI mode; shares SCLK/MOSI/MISO 22/21/5 with the LCD)
constexpr int8_t kPinSdCs = 4;
