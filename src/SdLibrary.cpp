#include "SdLibrary.h"

#include <Arduino.h>
#include <SD.h>
#include <SPI.h>

#include "pins.h"

namespace {
// Calibration knob: lower it if mounts or reads fail on a slow card. 20 MHz is safe for SDHC in SPI mode.
constexpr uint32_t kSdFreqHz = 20000000;
}  // namespace

bool sdMount() {
  // LovyanGFX on Arduino drives the LCD through the global SPI object and its transaction lock,
  // so the SD card can share it without a second bus init
  SD.end();  // a re-mount after a card swap needs a clean start
  if (!SD.begin(kPinSdCs, SPI, kSdFreqHz)) {
    log_w("SD: mount failed (no card, or not FAT32)");
    return false;
  }
  log_i("SD: mounted, type %u, %llu MB", SD.cardType(), SD.cardSize() / (1024 * 1024));
  return true;
}
