#pragma once

#include <stdint.h>

#include "Album.h"
#include "Artist.h"
#include "StorageLimits.h"
#include "Track.h"

// What is currently loaded for browsing
class Library {
public:
  Artist artists[kMaxArtists];
  uint16_t artistCount = 0;

  Album albums[kMaxAlbums];
  uint8_t albumCount = 0;
  int16_t albumsOf = -1;  // artist index the albums belong to, -1 = none loaded

  Track tracks[kMaxTracks];
  uint8_t trackCount = 0;
};
