#pragma once

#include <stdint.h>

#include "Artist.h"
#include "StorageLimits.h"

// What is currently loaded for browsing (albums and tracks join in step 7)
class Library {
public:
  Artist artists[kMaxArtists];
  uint16_t artistCount = 0;
};
