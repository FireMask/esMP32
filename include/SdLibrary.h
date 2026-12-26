#pragma once

#include <stddef.h>
#include <stdint.h>

#include "StorageLimits.h"
#include "Track.h"

constexpr const char* kSdMusicDir = "/music";

// MP3 files found in kSdMusicDir. Static, separate from the Navidrome Library so browsing state
// survives a trip to the SD screen.
struct SdLibrary {
  bool mounted = false;
  Track files[kMaxTracks];  // id = filename in kSdMusicDir, title = name without ".mp3" (ASCII),
                            // artist = "", durationSec = 0 (shown as --:--)
  uint8_t count = 0;
};

// Mounts the SD card on the SPI bus LovyanGFX already set up (global `SPI`, shared with the LCD).
// Call after lcd.init(). false = no card or unreadable (exFAT, wiring): show "No SD card".
bool sdMount();

// Fills lib.files from kSdMusicDir (root level, *.mp3, sorted by name); returns the count.
// Names that don't fit Track::id are skipped and logged.
uint8_t sdScan(SdLibrary& lib);

// ASCII name -> valid FAT32 name: rejected characters become '_', trailing dots and spaces go.
// Cut to fit size; never empty.
void sdSafeName(const char* in, char* out, size_t size);

// Runs fixed samples through sdSafeName; logs "sdSafeName ok" or the first failing input
bool sdSafeNameSelfCheck();
