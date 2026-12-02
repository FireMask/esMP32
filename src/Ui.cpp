#include "Ui.h"

#include <stdio.h>
#include <string.h>

#include "Display.h"
#include "FakeLibrary.h"
#include "Theme.h"

namespace {
const lgfx::IFont* const kFontHeader = &fonts::FreeSansBold9pt7b;
const lgfx::IFont* const kFontTitle = &fonts::FreeSans9pt7b;
const lgfx::IFont* const kFontSub = &fonts::Font2;

// Seconds as m:ss
void formatTime(char* buf, size_t size, uint32_t sec) {
  snprintf(buf, size, "%lu:%02lu", (unsigned long)(sec / 60), (unsigned long)(sec % 60));
}
}  // namespace

Ui::Ui(Display& lcd) : lcd(lcd) {}

void Ui::begin() {
  lcd.fillScreen(kColorBg);
  drawList();
}

void Ui::handleKey(char key) {
  switch (key) {
    case 'w': moveSelection(-1); break;
    case 's': moveSelection(1); break;
    case 'd':
      if (state.screen == Screen::AlbumList) {
        state.screen = Screen::TrackList;
        state.trackSel = 0;
        state.listTop = 0;
        drawList();
      }
      break;
    case 'a':
      if (state.screen == Screen::TrackList) {
        state.screen = Screen::AlbumList;
        // listTop is shared, so restore a scroll offset that keeps the album in view
        const int16_t maxTop = kLibraryCount > kVisibleRows ? kLibraryCount - kVisibleRows : 0;
        state.listTop = state.albumSel < maxTop ? state.albumSel : maxTop;
        drawList();
      }
      break;
  }
}

uint8_t Ui::listCount() const {
  return state.screen == Screen::AlbumList ? kLibraryCount : kLibrary[state.albumSel].trackCount;
}

uint8_t& Ui::listSel() {
  return state.screen == Screen::AlbumList ? state.albumSel : state.trackSel;
}

void Ui::moveSelection(int8_t delta) {
  if (state.screen == Screen::NowPlaying) return;
  uint8_t& sel = listSel();
  const int16_t next = sel + delta;
  if (next < 0 || next >= listCount()) return;  // no wrap-around

  const uint8_t prev = sel;
  sel = next;
  if (next < state.listTop) {
    state.listTop = next;
  } else if (next >= state.listTop + kVisibleRows) {
    state.listTop = next - kVisibleRows + 1;
  } else {
    // Still on screen: repaint only the two rows that changed
    drawRow(prev);
    drawRow(next);
    return;
  }
  drawList();
}

void Ui::drawHeader(const char* title) {
  lcd.fillRect(0, 0, kScreenW, kHeaderH, kColorBg);
  lcd.setFont(kFontHeader);
  lcd.setTextColor(kColorAccent);
  lcd.setTextDatum(textdatum_t::middle_left);
  drawTruncated(title, kPadX, kHeaderH / 2, kScreenW - 2 * kPadX);
  lcd.drawFastHLine(0, kHeaderH - 1, kScreenW, kColorAccent);
}

void Ui::drawList() {
  drawHeader(state.screen == Screen::AlbumList ? "Albums" : kLibrary[state.albumSel].title);
  // Each row paints its own background, so only the area below the last row is cleared (no flicker)
  const uint8_t count = listCount();
  uint8_t i = state.listTop;
  for (; i < count && i < state.listTop + kVisibleRows; i++) drawRow(i);
  const int16_t bottom = kListTop + (i - state.listTop) * kRowH;
  lcd.fillRect(0, bottom, kScreenW, kScreenH - bottom, kColorBg);
}

void Ui::drawRow(uint8_t index) {
  const Album& album = kLibrary[state.albumSel];
  const char* title;
  const char* sub;
  char subBuf[24];
  if (state.screen == Screen::AlbumList) {
    title = kLibrary[index].title;
    sub = kLibrary[index].artist;
  } else {
    const Track& track = album.tracks[index];
    char time[8];
    formatTime(time, sizeof(time), track.durationSec);
    snprintf(subBuf, sizeof(subBuf), "%u. %s", index + 1, time);
    title = track.title;
    sub = subBuf;
  }

  const bool selected = index == listSel();
  const int16_t y = kListTop + (index - state.listTop) * kRowH;
  const int16_t textW = kScreenW - 2 * kPadX;

  lcd.fillRect(0, y, kScreenW, kRowH, selected ? kColorAccent : kColorBg);
  lcd.setTextDatum(textdatum_t::top_left);

  lcd.setFont(kFontTitle);
  lcd.setTextColor(kColorText);
  drawTruncated(title, kPadX, y + 3, textW);

  lcd.setFont(kFontSub);
  lcd.setTextColor(selected ? kColorText : kColorTextDim);
  drawTruncated(sub, kPadX, y + 22, textW);
}

void Ui::drawTruncated(const char* text, int16_t x, int16_t y, int16_t maxW) {
  if (lcd.textWidth(text) <= maxW) {
    lcd.drawString(text, x, y);
    return;
  }
  // Built-in fonts are ASCII only, so "..." stands in for the ellipsis glyph
  char buf[96];
  size_t len = strlen(text);
  if (len > sizeof(buf) - 4) len = sizeof(buf) - 4;
  memcpy(buf, text, len);
  while (len > 0) {
    strcpy(buf + len, "...");
    if (lcd.textWidth(buf) <= maxW) break;
    len--;
  }
  lcd.drawString(buf, x, y);
}
