#pragma once

#include <stdint.h>

#include "StorageLimits.h"

struct Track {
  char id[kIdLen];        // kept for the streaming spec
  char title[kNameLen];
  char artist[kNameLen];  // the song's own artist
  uint16_t durationSec;
};
