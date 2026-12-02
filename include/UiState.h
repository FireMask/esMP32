#pragma once

#include <stdint.h>

#include "Screen.h"

struct UiState {
  Screen screen = Screen::AlbumList;
  uint8_t albumSel = 0;  // highlighted row in album list
  uint8_t trackSel = 0;  // highlighted row in track list
  uint8_t listTop = 0;   // first visible row (scroll offset), shared by both lists
};
