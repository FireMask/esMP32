#include "SdLibrary.h"

#include <Arduino.h>
#include <SD.h>
#include <SPI.h>

#include "Ascii.h"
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

namespace {
bool isMp3(const char* name) {
  const size_t len = strlen(name);
  return len > 4 && strcasecmp(name + len - 4, ".mp3") == 0;
}
}  // namespace

uint8_t sdScan(SdLibrary& lib) {
  lib.count = 0;
  File dir = SD.open(kSdMusicDir);
  if (!dir || !dir.isDirectory()) {
    log_w("SD: %s not found", kSdMusicDir);
    return 0;
  }
  for (File f = dir.openNextFile(); f; f = dir.openNextFile()) {
    const char* name = f.name();  // basename in Arduino-ESP32 3.x
    if (f.isDirectory() || !isMp3(name)) continue;
    if (strlen(name) >= kIdLen) {
      log_w("SD: skipped, name over %u chars: %s", kIdLen - 1, name);
      continue;
    }
    if (lib.count == kMaxTracks) {
      log_w("SD: more than %u files, the rest are skipped", kMaxTracks);
      break;
    }
    Track& t = lib.files[lib.count++];
    strlcpy(t.id, name, sizeof(t.id));
    char title[kIdLen];
    strlcpy(title, name, strlen(name) - 3);  // drop ".mp3"
    toAscii(title, t.title, sizeof(t.title));
    t.artist[0] = '\0';
    t.durationSec = 0;
  }
  // Insertion sort by filename: n <= 64, runs once per scan
  for (uint8_t i = 1; i < lib.count; i++) {
    const Track t = lib.files[i];
    uint8_t j = i;
    for (; j > 0 && strcmp(lib.files[j - 1].id, t.id) > 0; j--) lib.files[j] = lib.files[j - 1];
    lib.files[j] = t;
  }
  log_i("SD: %u MP3 in %s", lib.count, kSdMusicDir);
  return lib.count;
}

void sdSafeName(const char* in, char* out, size_t size) {
  strlcpy(out, in, size);
  for (char* c = out; *c; c++) {
    if ((uint8_t)*c < ' ' || strchr("\\/:*?\"<>|", *c)) *c = '_';
  }
  size_t len = strlen(out);
  while (len && (out[len - 1] == '.' || out[len - 1] == ' ')) out[--len] = '\0';
  if (!len) strlcpy(out, "_", size);
}

bool sdSafeNameSelfCheck() {
  const char* const samples[][2] = {
    {"Take On Me", "Take On Me"},
    {"AC/DC: Who?", "AC_DC_ Who_"},
    {"\\*\"<>|\t", "_______"},
    {"Wait...", "Wait"},
    {"12345678901234 6", "12345678901234"},  // the cut leaves a trailing space
    {"..", "_"},
    {"", "_"},
  };
  char out[16];
  for (const auto& s : samples) {
    sdSafeName(s[0], out, sizeof(out));
    if (strcmp(out, s[1]) != 0) {
      log_e("sdSafeName FAIL: expected \"%s\", got \"%s\"", s[1], out);
      return false;
    }
  }
  log_i("sdSafeName ok");
  return true;
}
