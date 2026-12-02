#include "Ui.h"

#include <Arduino.h>
#include <stdio.h>
#include <string.h>

#include "Display.h"
#include "FakeLibrary.h"
#include "Theme.h"
#include "WifiLink.h"

namespace {
const lgfx::IFont* const kFontHeader = &fonts::FreeSansBold9pt7b;
const lgfx::IFont* const kFontTitle = &fonts::FreeSans9pt7b;
const lgfx::IFont* const kFontSub = &fonts::Font2;

// Seconds as m:ss
void formatTime(char* buf, size_t size, uint32_t sec) {
  snprintf(buf, size, "%lu:%02lu", (unsigned long)(sec / 60), (unsigned long)(sec % 60));
}
}  // namespace

namespace {
// Now Playing layout (y positions)
constexpr int16_t kNpTrackNoY = 40;
constexpr int16_t kNpTitleY = 66;
constexpr int16_t kNpArtistY = 94;
constexpr int16_t kNpAlbumY = 118;
constexpr int16_t kNpIconCy = 190;
constexpr int16_t kNpIconR = 30;
constexpr int16_t kNpBarY = 256;
constexpr int16_t kNpBarH = 6;
constexpr int16_t kNpTimeY = 268;
// Title line height for the 9pt fonts: tall enough for descenders, short of the line below
constexpr int16_t kMarqueeH = 19;
constexpr int16_t kMarqueeGap = 40;          // px between the end of the text and its repeat
constexpr uint32_t kMarqueeStepMs = 25;      // calibration knob: 1px per step = 40 px/s
constexpr uint32_t kMarqueePauseMs = 1500;   // hold at the start of each loop so it's readable
constexpr int16_t kNpStripH = kNpTimeY + 16 - kNpBarY;  // bar + time row
}  // namespace

Ui::Ui(Display& lcd) : lcd(lcd), progressStrip(&lcd), marqueeStrip(&lcd) {}

void Ui::begin() {
  progressStrip.setColorDepth(16);
  progressStrip.createSprite(kScreenW, kNpStripH);  // ~9.6 KB, allocated once
  marqueeStrip.setColorDepth(16);
  marqueeStrip.createSprite(kScreenW - 2 * kPadX, kMarqueeH);  // ~6 KB, allocated once
  boot();
}

void Ui::boot() {
  showStatus("Connecting WiFi...", false);
  if (!wifiConnect(15000)) {
    state.failed = LoadKind::Artists;  // boot load: retry redoes the whole boot
    showStatus("No WiFi", true);
    return;
  }
  state.failed = LoadKind::None;
  showStatus("Loading artists...", false);
  // ponytail: result only logged for now; step 6 shows errors and the artist list
  log_i("getArtists: %s", fetchResultName(client.fetchArtists(lib)));
  // Temporary boot dump, removed in step 8
  log_i("Artists: %u", lib.artistCount);
  for (uint16_t i = 0; i < lib.artistCount && i < 10; i++) {
    log_i("  %s (%u albums)", lib.artists[i].name, lib.artists[i].albumCount);
  }
  showList(Screen::AlbumList);
}

void Ui::showStatus(const char* message, bool retry) {
  state.screen = Screen::Status;
  marquee.text = nullptr;
  lcd.fillScreen(kColorBg);
  lcd.setTextDatum(textdatum_t::middle_center);
  lcd.setFont(kFontTitle);
  lcd.setTextColor(kColorText);
  lcd.drawString(message, kScreenW / 2, kScreenH / 2);
  if (retry) {
    lcd.setFont(kFontSub);
    lcd.setTextColor(kColorTextDim);
    lcd.drawString("d: retry", kScreenW / 2, kScreenH / 2 + 28);
  }
}

void Ui::handleKey(char key) {
  switch (key) {
    case 'w': moveSelection(-1); break;
    case 's': moveSelection(1); break;
    case 'd':
      if (state.screen == Screen::Status) {
        if (state.failed == LoadKind::Artists) boot();
      } else if (state.screen == Screen::AlbumList) {
        state.trackSel = 0;
        showList(Screen::TrackList);
      } else if (state.screen == Screen::TrackList) {
        loadAlbum(state.albumSel);
        startTrack(state.trackSel);
        showNowPlaying();
      }
      break;
    case 'a':
      if (state.screen == Screen::TrackList) {
        showList(Screen::AlbumList);
      } else if (state.screen == Screen::NowPlaying) {
        // Back to the list Now Playing was opened from; playback continues
        showList(npReturn);
      }
      break;
    case 'p':
      if (state.screen == Screen::NowPlaying) {
        playback.playing = !playback.playing;  // update() keeps lastTickMs fresh, so no jump on resume
        drawPlayIcon();
      } else if (playback.loaded) {
        showNowPlaying();
      }
      break;
    case 'n': skipTrack(1); break;
    case 'b': skipTrack(-1); break;
  }
}

void Ui::skipTrack(int8_t delta) {
  if (!playback.loaded) return;
  const int16_t next = playback.track + delta;
  if (next < 0 || next >= playback.trackCount) return;  // no wrap-around
  const bool wasPlaying = playback.playing;
  startTrack(next);
  playback.playing = wasPlaying;  // skipping keeps play/pause as it was
  if (state.screen == Screen::NowPlaying) drawNowPlaying();
}

void Ui::update() {
  const uint32_t now = millis();
  if (marquee.text && (int32_t)(now - marquee.nextStepMs) >= 0) {
    marquee.offset = (marquee.offset + 1) % (marquee.textW + kMarqueeGap);
    marquee.nextStepMs = now + (marquee.offset == 0 ? kMarqueePauseMs : kMarqueeStepMs);
    drawMarquee();
  }

  if (!playback.loaded) return;
  if (playback.playing) playback.posMs += now - playback.lastTickMs;  // unsigned: overflow-safe
  playback.lastTickMs = now;

  const uint32_t totalMs = playback.tracks[playback.track].durationSec * 1000UL;
  if (playback.posMs >= totalMs) {
    if (playback.track + 1 < playback.trackCount) {
      startTrack(playback.track + 1);  // auto-advance
      if (state.screen == Screen::NowPlaying) drawNowPlaying();
    } else {
      // End of album: stop paused at the end of the last track
      playback.posMs = totalMs;
      playback.playing = false;
      if (state.screen == Screen::NowPlaying) drawPlayIcon();
    }
  }
  if (state.screen == Screen::NowPlaying && playback.posMs / 1000 != drawnSec) drawProgress();
}

void Ui::showList(Screen screen) {
  state.screen = screen;
  // listTop is shared by both lists, so pick an offset that keeps the selection in view
  const uint8_t count = listCount();
  const uint8_t maxTop = count > kVisibleRows ? count - kVisibleRows : 0;
  const uint8_t sel = listSel();
  state.listTop = sel < maxTop ? sel : maxTop;
  drawList();
}

void Ui::showNowPlaying() {
  npReturn = state.screen;
  state.screen = Screen::NowPlaying;
  drawNowPlaying();
}

void Ui::loadAlbum(uint8_t album) {
  const Album& src = kLibrary[album];
  strlcpy(playback.albumTitle, src.title, sizeof(playback.albumTitle));
  playback.trackCount = src.trackCount;
  memcpy(playback.tracks, src.tracks, src.trackCount * sizeof(Track));
  playback.loaded = true;
}

void Ui::startTrack(uint8_t track) {
  playback.track = track;
  playback.playing = true;
  playback.posMs = 0;
  playback.lastTickMs = millis();
}

uint8_t Ui::listCount() const {
  return state.screen == Screen::AlbumList ? kLibraryCount : kLibrary[state.albumSel].trackCount;
}

uint8_t& Ui::listSel() {
  return state.screen == Screen::AlbumList ? state.albumSel : state.trackSel;
}

void Ui::moveSelection(int8_t delta) {
  if (state.screen == Screen::NowPlaying || state.screen == Screen::Status) return;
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
  if (selected) startMarquee(title, kFontTitle, y + 3, kColorText, kColorAccent);

  lcd.setFont(kFontSub);
  lcd.setTextColor(selected ? kColorText : kColorTextDim);
  drawTruncated(sub, kPadX, y + 22, textW);
}

void Ui::drawNowPlaying() {
  const Track& track = playback.tracks[playback.track];
  const int16_t textW = kScreenW - 2 * kPadX;

  drawHeader("Now Playing");
  lcd.fillRect(0, kHeaderH, kScreenW, kScreenH - kHeaderH, kColorBg);
  lcd.setTextDatum(textdatum_t::top_left);

  char buf[24];
  snprintf(buf, sizeof(buf), "Track %u/%u", playback.track + 1, playback.trackCount);
  lcd.setFont(kFontSub);
  lcd.setTextColor(kColorTextDim);
  lcd.drawString(buf, kPadX, kNpTrackNoY);

  lcd.setFont(kFontHeader);
  lcd.setTextColor(kColorText);
  drawTruncated(track.title, kPadX, kNpTitleY, textW);
  startMarquee(track.title, kFontHeader, kNpTitleY, kColorText, kColorBg);

  lcd.setFont(kFontTitle);
  drawTruncated(track.artist, kPadX, kNpArtistY, textW);

  lcd.setFont(kFontSub);
  lcd.setTextColor(kColorTextDim);
  drawTruncated(playback.albumTitle, kPadX, kNpAlbumY, textW);

  drawPlayIcon();
  drawProgress();
}

void Ui::drawPlayIcon() {
  const int16_t cx = kScreenW / 2;
  const int16_t cy = kNpIconCy;
  lcd.fillCircle(cx, cy, kNpIconR, kColorAccent);
  if (playback.playing) {
    // Pause: two bars
    lcd.fillRect(cx - 10, cy - 12, 7, 24, kColorText);
    lcd.fillRect(cx + 3, cy - 12, 7, 24, kColorText);
  } else {
    // Play: triangle, nudged right so it looks centered
    lcd.fillTriangle(cx - 8, cy - 14, cx - 8, cy + 14, cx + 14, cy, kColorText);
  }
}

void Ui::drawProgress() {
  const Track& track = playback.tracks[playback.track];
  const uint32_t totalMs = track.durationSec * 1000UL;
  const int16_t barW = kScreenW - 2 * kPadX;
  const int16_t fillW = totalMs ? (int64_t)barW * playback.posMs / totalMs : 0;
  drawnSec = playback.posMs / 1000;

  // Bar + times are drawn off-screen in a strip sprite, then pushed at once (no flicker)
  progressStrip.fillScreen(kColorBg);
  progressStrip.fillRect(kPadX, 0, fillW, kNpBarH, kColorAccent);
  progressStrip.fillRect(kPadX + fillW, 0, barW - fillW, kNpBarH, kColorTrack);

  char elapsed[8], total[8];
  formatTime(elapsed, sizeof(elapsed), drawnSec);
  formatTime(total, sizeof(total), track.durationSec);
  progressStrip.setFont(kFontSub);
  progressStrip.setTextColor(kColorTextDim);
  progressStrip.setTextDatum(textdatum_t::top_left);
  progressStrip.drawString(elapsed, kPadX, kNpTimeY - kNpBarY);
  progressStrip.setTextDatum(textdatum_t::top_right);
  progressStrip.drawString(total, kScreenW - kPadX, kNpTimeY - kNpBarY);
  progressStrip.pushSprite(0, kNpBarY);
}

void Ui::startMarquee(const char* text, const lgfx::IFont* font, int16_t y, uint16_t fg,
                      uint16_t bg) {
  marqueeStrip.setFont(font);
  const int16_t textW = marqueeStrip.textWidth(text);
  if (textW <= marqueeStrip.width()) {
    marquee.text = nullptr;  // fits: stays still, already drawn by the caller
    return;
  }
  marquee = {text, y, textW, 0, fg, bg, millis() + kMarqueePauseMs};
  drawMarquee();  // replaces the truncated text the caller drew
}

void Ui::drawMarquee() {
  marqueeStrip.fillScreen(marquee.bg);
  marqueeStrip.setTextColor(marquee.fg);
  marqueeStrip.setTextDatum(textdatum_t::top_left);
  // Second copy trails the first, so the text loops seamlessly
  marqueeStrip.drawString(marquee.text, -marquee.offset, 0);
  marqueeStrip.drawString(marquee.text, -marquee.offset + marquee.textW + kMarqueeGap, 0);
  marqueeStrip.pushSprite(kPadX, marquee.y);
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
