#pragma once

#include <stdint.h>

#include <LovyanGFX.hpp>

#include "Playback.h"
#include "UiState.h"

class Display;

class Ui {
public:
  explicit Ui(Display& lcd);
  void begin();  // draw the initial screen
  void handleKey(char key);
  void update();  // call every loop(): advances playback, repaints what changed

private:
  // Album list and track list share the same list logic, picked by state.screen
  uint8_t listCount() const;
  uint8_t& listSel();
  void moveSelection(int8_t delta);
  void showList(Screen screen);  // switch to a list screen, keeping its selection in view
  void showNowPlaying();
  void startTrack(uint8_t album, uint8_t track);
  void skipTrack(int8_t delta);  // n / b: stays within the album

  void drawHeader(const char* title);
  void drawList();
  void drawRow(uint8_t index);
  void drawNowPlaying();
  void drawPlayIcon();
  void drawProgress();
  // Draw text clipped to maxW, ending in "..." when it doesn't fit
  void drawTruncated(const char* text, int16_t x, int16_t y, int16_t maxW);

  Display& lcd;
  UiState state;
  Playback playback;
  lgfx::LGFX_Sprite progressStrip;  // progress bar + times, pushed as one strip
  uint32_t drawnSec = 0;            // elapsed second currently on screen
};
