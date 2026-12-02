#include "Ui.h"

#include <string.h>

#include "Display.h"
#include "FakeLibrary.h"
#include "Theme.h"

namespace {
const lgfx::IFont* const kFontHeader = &fonts::FreeSansBold9pt7b;
const lgfx::IFont* const kFontTitle = &fonts::FreeSans9pt7b;
const lgfx::IFont* const kFontSub = &fonts::Font2;
}  // namespace

Ui::Ui(Display& lcd) : lcd(lcd) {}

void Ui::begin() {
  lcd.fillScreen(kColorBg);
  drawAlbumList();
}

void Ui::handleKey(char key) {
  switch (key) {
    case 'w': moveSelection(-1); break;
    case 's': moveSelection(1); break;
  }
}

void Ui::moveSelection(int8_t delta) {
  const int16_t next = state.albumSel + delta;
  if (next < 0 || next >= kLibraryCount) return;  // no wrap-around

  const uint8_t prev = state.albumSel;
  state.albumSel = next;
  if (next < state.listTop) {
    state.listTop = next;
  } else if (next >= state.listTop + kVisibleRows) {
    state.listTop = next - kVisibleRows + 1;
  } else {
    // Still on screen: repaint only the two rows that changed
    drawAlbumRow(prev);
    drawAlbumRow(next);
    return;
  }
  drawAlbumList();
}

void Ui::drawHeader(const char* title) {
  lcd.fillRect(0, 0, kScreenW, kHeaderH, kColorBg);
  lcd.setFont(kFontHeader);
  lcd.setTextColor(kColorAccent);
  lcd.setTextDatum(textdatum_t::middle_left);
  drawTruncated(title, kPadX, kHeaderH / 2, kScreenW - 2 * kPadX);
  lcd.drawFastHLine(0, kHeaderH - 1, kScreenW, kColorAccent);
}

void Ui::drawAlbumList() {
  drawHeader("Albums");
  // Each row paints its own background, so only the area below the last row is cleared (no flicker)
  uint8_t i = state.listTop;
  for (; i < kLibraryCount && i < state.listTop + kVisibleRows; i++) drawAlbumRow(i);
  const int16_t bottom = kListTop + (i - state.listTop) * kRowH;
  lcd.fillRect(0, bottom, kScreenW, kScreenH - bottom, kColorBg);
}

void Ui::drawAlbumRow(uint8_t index) {
  const Album& album = kLibrary[index];
  const bool selected = index == state.albumSel;
  const int16_t y = kListTop + (index - state.listTop) * kRowH;
  const int16_t textW = kScreenW - 2 * kPadX;

  lcd.fillRect(0, y, kScreenW, kRowH, selected ? kColorAccent : kColorBg);
  lcd.setTextDatum(textdatum_t::top_left);

  lcd.setFont(kFontTitle);
  lcd.setTextColor(kColorText);
  drawTruncated(album.title, kPadX, y + 3, textW);

  lcd.setFont(kFontSub);
  lcd.setTextColor(selected ? kColorText : kColorTextDim);
  drawTruncated(album.artist, kPadX, y + 22, textW);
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
