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
  lib.count = lib.folderCount = 0;
  const bool root = !lib.folder[0];
  char path[kIdLen + 8];
  snprintf(path, sizeof(path), root ? "%s" : "%s/%s", kSdMusicDir, lib.folder);
  File dir = SD.open(path);
  if (!dir || !dir.isDirectory()) {
    log_w("SD: %s not found", path);
    return 0;
  }
  // Names only: opening every file makes the scan long enough to interrupt a playing track
  bool isFolder = false;
  const uint32_t start = millis();
  for (String p = dir.getNextFileName(&isFolder); p.length(); p = dir.getNextFileName(&isFolder)) {
    const char* name = p.c_str() + p.lastIndexOf('/') + 1;
    if (isFolder ? !root : !isMp3(name)) continue;
    if (strlen(name) >= kIdLen) {
      log_w("SD: skipped, name over %u chars: %s", kIdLen - 1, name);
      continue;
    }
    if (lib.count == kMaxTracks) {
      log_w("SD: more than %u entries, the rest are skipped", kMaxTracks);
      break;
    }
    // Insert sorted by filename, folders before files: n <= 64, runs once per scan
    const uint8_t first = isFolder ? 0 : lib.folderCount;
    uint8_t i = lib.count++;
    if (isFolder) {
      for (; i > lib.folderCount; i--) lib.files[i] = lib.files[i - 1];
      lib.folderCount++;
    }
    for (; i > first && strcmp(lib.files[i - 1].id, name) > 0; i--) lib.files[i] = lib.files[i - 1];
    Track& t = lib.files[i];
    strlcpy(t.id, name, sizeof(t.id));
    char title[kIdLen];
    strlcpy(title, name, isFolder ? sizeof(title) : strlen(name) - 3);  // drop ".mp3"
    toAscii(title, t.title, sizeof(t.title));
    t.artist[0] = '\0';
    t.durationSec = 0;
  }
  log_i("SD: %u folders, %u MP3 in %s (%lu ms)", lib.folderCount,
        lib.count - lib.folderCount, path, millis() - start);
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
