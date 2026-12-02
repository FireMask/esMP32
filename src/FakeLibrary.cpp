#include "FakeLibrary.h"

namespace {

const Track kNightDriveTracks[] = {
  {"", "Neon Underpass", "The Overpass", 214},
  {"", "Tail Lights", "The Overpass", 187},
  {"", "The Unbearable Lightness of Driving Home at 4AM", "The Overpass", 305},  // marquee test
  {"", "Exit 42", "The Overpass", 10},  // short: auto-advance test
  {"", "Static on the Radio", "The Overpass", 241},
};

const Track kPaperBoatsTracks[] = {
  {"", "Fold", "Mira Lune", 132},
  {"", "Harbor", "Mira Lune", 276},
  {"", "Low Tide", "Mira Lune", 198},
};

const Track kCopperFieldsTracks[] = {
  {"", "Rust Belt Sunrise", "Hollow Plains Collective", 223},
  {"", "Grain Elevator", "Hollow Plains Collective", 251},
  {"", "Dust Devils", "Hollow Plains Collective", 169},
  {"", "Wire Fence", "Hollow Plains Collective", 204},
  {"", "County Line", "Hollow Plains Collective", 288},
  {"", "Combine Lullaby", "Hollow Plains Collective", 312},
  {"", "Barn Owl", "Hollow Plains Collective", 157},
  {"", "Last Harvest", "Hollow Plains Collective", 341},
};

const Track kGlassGardenTracks[] = {
  {"", "Greenhouse", "Verdant", 245},
  {"", "Condensation", "Verdant", 199},
  {"", "Fern Spiral", "Verdant", 263},
  {"", "Shattered Pane", "Verdant", 181},
};

const Track kTidalTracks[] = {
  {"", "Undertow", "Sea of Static", 228},
  {"", "Salt Lines", "Sea of Static", 193},
  {"", "Moon Pull", "Sea of Static", 255},
  {"", "Breakwater", "Sea of Static", 210},
  {"", "Ebb", "Sea of Static", 174},
  {"", "Driftwood Choir", "Sea of Static", 296},
};

const Track kSignalTracks[] = {
  {"", "Carrier Wave", "Relay Nine", 201},
  {"", "Packet Loss", "Relay Nine", 166},
  {"", "Handshake", "Relay Nine", 239},
};

const Track kLanternTracks[] = {
  {"", "Paper Lantern", "Wren & Ash", 247},
  {"", "Moth", "Wren & Ash", 182},
  {"", "Wick", "Wren & Ash", 205},
  {"", "Ember Waltz", "Wren & Ash", 271},
  {"", "Smoke Signals", "Wren & Ash", 233},
  {"", "Dawn Patrol", "Wren & Ash", 218},
  {"", "Ashes", "Wren & Ash", 160},
};

const Track kQuietHoursTracks[] = {
  {"", "3 AM", "Mira Lune", 195},
  {"", "Kettle", "Mira Lune", 142},
  {"", "Floorboards", "Mira Lune", 226},
  {"", "Insomnia Blues", "Mira Lune", 284},
};

const Track kMountainTracks[] = {
  {"", "Switchback", "Granite Echo", 262},
  {"", "Scree", "Granite Echo", 178},
  {"", "Thin Air", "Granite Echo", 307},
  {"", "Summit Fever", "Granite Echo", 249},
  {"", "Descent", "Granite Echo", 221},
};

const Track kArcadeTracks[] = {
  {"", "Insert Coin", "Bit Shifters", 121},
  {"", "High Score", "Bit Shifters", 188},
  {"", "Pixel Rain", "Bit Shifters", 207},
  {"", "Continue?", "Bit Shifters", 96},
  {"", "Game Over Is Just a Suggestion", "Bit Shifters", 232},
  {"", "Attract Mode", "Bit Shifters", 254},
  {"", "Credits", "Bit Shifters", 175},
  {"", "Bonus Stage", "Bit Shifters", 199},
};

}  // namespace

const FakeAlbum kLibrary[] = {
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
