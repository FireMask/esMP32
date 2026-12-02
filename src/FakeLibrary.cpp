#include "FakeLibrary.h"

namespace {

const Track kNightDriveTracks[] = {
  {"Neon Underpass", 214},
  {"Tail Lights", 187},
  {"The Unbearable Lightness of Driving Home at Four in the Morning", 305},  // marquee test
  {"Exit 42", 10},  // short: auto-advance test
  {"Static on the Radio", 241},
};

const Track kPaperBoatsTracks[] = {
  {"Fold", 132},
  {"Harbor", 276},
  {"Low Tide", 198},
};

const Track kCopperFieldsTracks[] = {
  {"Rust Belt Sunrise", 223},
  {"Grain Elevator", 251},
  {"Dust Devils", 169},
  {"Wire Fence", 204},
  {"County Line", 288},
  {"Combine Lullaby", 312},
  {"Barn Owl", 157},
  {"Last Harvest", 341},
};

const Track kGlassGardenTracks[] = {
  {"Greenhouse", 245},
  {"Condensation", 199},
  {"Fern Spiral", 263},
  {"Shattered Pane", 181},
};

}  // namespace

const Album kLibrary[] = {
  {"Night Drive", "The Overpass", kNightDriveTracks, sizeof(kNightDriveTracks) / sizeof(Track)},
  {"Paper Boats", "Mira Lune", kPaperBoatsTracks, sizeof(kPaperBoatsTracks) / sizeof(Track)},
  {"Copper Fields", "Hollow Plains Collective", kCopperFieldsTracks,
   sizeof(kCopperFieldsTracks) / sizeof(Track)},
  {"Glass Garden", "Verdant", kGlassGardenTracks, sizeof(kGlassGardenTracks) / sizeof(Track)},
};

const uint8_t kLibraryCount = sizeof(kLibrary) / sizeof(kLibrary[0]);
