#pragma once

#include <stdint.h>

#include "Album.h"

// Hardcoded library in flash until Navidrome lands. ASCII only: built-in fonts have no accents.
extern const Album kLibrary[];
extern const uint8_t kLibraryCount;
