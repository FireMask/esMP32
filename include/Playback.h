#pragma once

#include <stdint.h>

#include "StorageLimits.h"
#include "Track.h"

// Owns a copy of the playing album, so browsing elsewhere never disturbs it
struct Playback {
  bool loaded = false;  // false = nothing loaded
  char albumTitle[kNameLen];
  Track tracks[kMaxTracks];
  uint8_t trackCount = 0;
  uint8_t track = 0;
  bool playing = false;
  uint32_t posMs = 0;       // elapsed position, frozen while paused
  uint32_t lastTickMs = 0;  // millis() at the last update, used to advance posMs
};
