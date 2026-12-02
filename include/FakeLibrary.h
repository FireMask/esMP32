#pragma once

#include <stdint.h>

#include "Track.h"

// ponytail: temporary, deleted in step 8 once the UI reads the real library
struct FakeAlbum {
  const char* title;
  const char* artist;
  const Track* tracks;
  uint8_t trackCount;
};

// Hardcoded library in flash until Navidrome lands. ASCII only: built-in fonts have no accents.
extern const FakeAlbum kLibrary[];
extern const uint8_t kLibraryCount;
