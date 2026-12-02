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

const Track kTidalTracks[] = {
  {"Undertow", 228},
  {"Salt Lines", 193},
  {"Moon Pull", 255},
  {"Breakwater", 210},
  {"Ebb", 174},
  {"Driftwood Choir", 296},
};

const Track kSignalTracks[] = {
  {"Carrier Wave", 201},
  {"Packet Loss", 166},
  {"Handshake", 239},
};

const Track kLanternTracks[] = {
  {"Paper Lantern", 247},
  {"Moth", 182},
  {"Wick", 205},
  {"Ember Waltz", 271},
  {"Smoke Signals", 233},
  {"Dawn Patrol", 218},
  {"Ashes", 160},
};

const Track kQuietHoursTracks[] = {
  {"3 AM", 195},
  {"Kettle", 142},
  {"Floorboards", 226},
  {"Insomnia Blues", 284},
};

const Track kMountainTracks[] = {
  {"Switchback", 262},
  {"Scree", 178},
  {"Thin Air", 307},
  {"Summit Fever", 249},
  {"Descent", 221},
};

const Track kArcadeTracks[] = {
  {"Insert Coin", 121},
  {"High Score", 188},
  {"Pixel Rain", 207},
  {"Continue?", 96},
  {"Game Over Is Just a Suggestion", 232},
  {"Attract Mode", 254},
  {"Credits", 175},
  {"Bonus Stage", 199},
};

}  // namespace

const Album kLibrary[] = {
  {"Night Drive", "The Overpass", kNightDriveTracks, sizeof(kNightDriveTracks) / sizeof(Track)},
  {"Paper Boats", "Mira Lune", kPaperBoatsTracks, sizeof(kPaperBoatsTracks) / sizeof(Track)},
  {"Copper Fields", "Hollow Plains Collective", kCopperFieldsTracks,
   sizeof(kCopperFieldsTracks) / sizeof(Track)},
  {"Glass Garden", "Verdant", kGlassGardenTracks, sizeof(kGlassGardenTracks) / sizeof(Track)},
  {"Tidal", "Sea of Static", kTidalTracks, sizeof(kTidalTracks) / sizeof(Track)},
  {"Signal", "Relay Nine", kSignalTracks, sizeof(kSignalTracks) / sizeof(Track)},
  {"Songs for Lanterns and Long Walks Home", "Wren & Ash", kLanternTracks,  // truncation test
   sizeof(kLanternTracks) / sizeof(Track)},
  {"Quiet Hours", "Mira Lune", kQuietHoursTracks, sizeof(kQuietHoursTracks) / sizeof(Track)},
  {"Altitude", "Granite Echo", kMountainTracks, sizeof(kMountainTracks) / sizeof(Track)},
  {"Arcade Nights", "Bit Shifters", kArcadeTracks, sizeof(kArcadeTracks) / sizeof(Track)},
};

const uint8_t kLibraryCount = sizeof(kLibrary) / sizeof(kLibrary[0]);
