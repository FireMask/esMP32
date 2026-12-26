#pragma once

#include <stddef.h>
#include <stdint.h>

#include "StorageLimits.h"
#include "Track.h"

constexpr const char* kSdMusicDir = "/music";

// Album folders and MP3 files found in one folder of the card. Static, separate from the Navidrome Library so browsing state
// survives a trip to the SD screen.
struct SdLibrary {
  bool mounted = false;
  char folder[kIdLen] = "";  // open folder inside kSdMusicDir, "" = kSdMusicDir itself
  uint8_t folderCount = 0;   // files[0..folderCount) are folders (id = folder name)
  Track files[kMaxTracks];   // id = filename, title = name without ".mp3" (ASCII),
                             // artist = "", durationSec = 0 (shown as --:--)
  uint8_t count = 0;         // folders + files
};

// Mounts the SD card on the SPI bus LovyanGFX already set up (global `SPI`, shared with the LCD).
// Call after lcd.init(). false = no card or unreadable (exFAT, wiring): show "No SD card".
bool sdMount();

// Fills lib.files from lib.folder: its folders first (only in kSdMusicDir, one level deep), then
// its *.mp3, each sorted by name. Returns the count.
// Names that don't fit Track::id are skipped and logged.
uint8_t sdScan(SdLibrary& lib);

// ASCII name -> valid FAT32 name: rejected characters become '_', trailing dots and spaces go.
// Cut to fit size; never empty.
void sdSafeName(const char* in, char* out, size_t size);

// Runs fixed samples through sdSafeName; logs "sdSafeName ok" or the first failing input
bool sdSafeNameSelfCheck();
