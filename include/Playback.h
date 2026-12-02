#pragma once

#include <stdint.h>

#include "StorageLimits.h"
#include "StreamError.h"
#include "Track.h"

// Owns a copy of the playing album, so browsing elsewhere never disturbs it
struct Playback {
  bool loaded = false;  // false = nothing loaded
  char albumTitle[kNameLen];
  Track tracks[kMaxTracks];
  uint8_t trackCount = 0;
  uint8_t track = 0;
  bool playing = false;  // play/pause intent; position comes from AudioPlayer::positionMs()
  StreamError error = StreamError::None;  // last track stopped on this; shown on Now Playing
};
