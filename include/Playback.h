#pragma once

#include <stdint.h>

struct Playback {
  int8_t album = -1;        // -1 = nothing loaded
  uint8_t track = 0;
  bool playing = false;
  uint32_t posMs = 0;       // elapsed position, frozen while paused
  uint32_t lastTickMs = 0;  // millis() at the last update, used to advance posMs
};
