#pragma once

#include <stdint.h>

#include "UiState.h"

class Display;

class Ui {
public:
  explicit Ui(Display& lcd);
  void begin();  // draw the initial screen
  void handleKey(char key);

private:
  void moveSelection(int8_t delta);
  void drawHeader(const char* title);
  void drawAlbumList();
  void drawAlbumRow(uint8_t index);
  // Draw text clipped to maxW, ending in "..." when it doesn't fit
  void drawTruncated(const char* text, int16_t x, int16_t y, int16_t maxW);

  Display& lcd;
  UiState state;
};
