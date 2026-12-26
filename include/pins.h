#pragma once

#include <stdint.h>

// Waveshare ESP32-C6-LCD-1.47 pins: https://docs.waveshare.com/ESP32-C6-LCD-1.47
constexpr int8_t kPinLcdSclk = 7;
constexpr int8_t kPinLcdMosi = 6;
constexpr int8_t kPinLcdMiso = 5;  // shared with SD
constexpr int8_t kPinLcdDc = 15;
constexpr int8_t kPinLcdCs = 14;
constexpr int8_t kPinLcdRst = 21;
constexpr int8_t kPinLcdBl = 22;

// GY-PCM5102A I2S DAC (header pins; not strapping/USB, no conflict with LCD/SD/LED)
constexpr int8_t kPinI2sBck = 1;
constexpr int8_t kPinI2sLck = 2;
constexpr int8_t kPinI2sDin = 3;

// Onboard microSD (SPI mode; shares SCLK/MOSI/MISO 7/6/5 with the LCD)
constexpr int8_t kPinSdCs = 4;
