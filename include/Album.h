#pragma once

#include <stdint.h>

#include "Track.h"

struct Album {
  const char* title;
  const char* artist;
  const Track* tracks;
  uint8_t trackCount;
};
