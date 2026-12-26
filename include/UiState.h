#pragma once

#include <stdint.h>

#include "LoadKind.h"
#include "Screen.h"

struct UiState {
  Screen screen = Screen::Status;
  uint16_t artistSel = 0;            // highlighted row in artist list
  uint8_t albumSel = 0;              // highlighted row in album list
  uint8_t trackSel = 0;              // highlighted row in track list
  uint8_t sdSel = 0;                 // highlighted row in the SD list
  uint16_t listTop = 0;              // first visible row, shared by all lists (artists can pass 255)
  LoadKind failed = LoadKind::None;  // set while an error with "d: retry" is shown
};
