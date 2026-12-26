#include "Ui.h"

#include <Arduino.h>
#include <SD.h>
#include <stdio.h>
#include <string.h>

#include "Ascii.h"
#include "AudioConfig.h"
#include "AudioPlayer.h"
#include "Display.h"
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
// Estimated size of a downloaded track; smaller if the source is below kDownloadMaxBitRate
uint32_t downloadBytes(uint16_t durationSec) {
  return durationSec * (kDownloadMaxBitRate * 1000UL / 8);
}
// Short error line for the status screen and list area
const char* errorMessage(FetchResult r) {
  switch (r) {
    case FetchResult::NoWifi: return "No WiFi";
    case FetchResult::Network: return "Server unreachable";
    case FetchResult::Auth: return "Auth failed";
    default: return "Bad response";
  }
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
constexpr int16_t kNpErrorY = 230;  // between the play icon and the bar
constexpr int16_t kNpBarY = 256;
constexpr int16_t kNpBarH = 6;
constexpr int16_t kNpTimeY = 268;
// Title line height for the 9pt fonts: tall enough for descenders, short of the line below
constexpr int16_t kMarqueeH = 19;
constexpr int16_t kMarqueeGap = 40;          // px between the end of the text and its repeat
constexpr uint32_t kMarqueeStepMs = 25;      // calibration knob: 1px per step = 40 px/s
constexpr uint32_t kMarqueePauseMs = 1500;   // hold at the start of each loop so it's readable
// Download screen: Now Playing's lines, with the bar or the final message in the middle
constexpr int16_t kDlBarY = 170;
constexpr int16_t kDlHintY = 200;
constexpr uint32_t kDlRedrawMs = 500;
constexpr int16_t kNpStripH = kNpTimeY + 16 - kNpBarY;  // bar + time row
}  // namespace

Ui::Ui(Display& lcd, AudioPlayer& player)
    : lcd(lcd), player(player), progressStrip(&lcd), marqueeStrip(&lcd) {}

void Ui::begin() {
  progressStrip.setColorDepth(16);
  progressStrip.createSprite(kScreenW, kNpStripH);  // ~9.6 KB, allocated once
  marqueeStrip.setColorDepth(16);
  marqueeStrip.createSprite(kScreenW - 2 * kPadX, kMarqueeH);  // ~6 KB, allocated once
  boot();
}

void Ui::boot() {
  state.failed = LoadKind::Artists;  // boot load: until it succeeds, retry redoes the whole boot
  showStatus("Connecting WiFi...", false);
  if (!wifiConnect(15000)) {
    showStatus(errorMessage(FetchResult::NoWifi), true);
    return;
  }
  if (!lib.artistCount) {
    showStatus("Loading artists...", false);
    const FetchResult result = client.fetchArtists(lib);
    log_i("getArtists: %s, %u artists", fetchResultName(result), lib.artistCount);
    if (result != FetchResult::Ok) {
      showStatus(errorMessage(result), true);
      return;
    }
    state.artistSel = 0;
  }
  state.failed = LoadKind::None;
  showList(Screen::ArtistList);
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
    case 'i': player.logStats("stats"); break;  // on demand, any screen
    case 'd':
      if (state.screen == Screen::Status) {
        if (state.failed == LoadKind::Artists) boot();
      } else if (state.screen == Screen::ArtistList) {
        if (lib.artistCount) openArtist();
      } else if (state.screen == Screen::AlbumList) {
        if (listFailed()) openArtist();  // retry
        else if (lib.albumCount) openAlbum();
      } else if (state.screen == Screen::TrackList) {
        if (listFailed()) {
          openAlbum();  // retry
        } else if (lib.trackCount) {
          loadAlbum();
          startTrack(state.trackSel);
          showNowPlaying();
        }
      } else if (state.screen == Screen::SdList) {
        if (!sdLib.count) {
          openSd();  // retry
        } else if (state.sdSel < sdLib.folderCount) {
          openSdFolder(sdLib.files[state.sdSel].id);
        } else {
          loadSd();
          startTrack(state.sdSel - sdLib.folderCount);
          showNowPlaying();
        }
      } else if (state.screen == Screen::Download) {
        if (state.failed == LoadKind::Download) downloadAlbum();  // retry
      }
      break;
    case 'o':
      if (state.screen == Screen::SdList) break;
      if (playback.loaded && playback.fromSd) showList(Screen::SdList);  // playback continues
      else openSd();
      break;
    case 'a':
      if (state.screen == Screen::AlbumList) {
        state.failed = LoadKind::None;
        showList(Screen::ArtistList);
      } else if (state.screen == Screen::TrackList) {
        state.failed = LoadKind::None;
        showList(Screen::AlbumList);  // albums stay loaded: no fetch
      } else if (state.screen == Screen::NowPlaying) {
        // Back to the list Now Playing was opened from; playback continues
        showList(npReturn);
      } else if (state.screen == Screen::Download) {
        state.failed = LoadKind::None;
        showList(Screen::TrackList);
      } else if (state.screen == Screen::SdList && sdLib.folder[0]) {
        openSdFolder("");  // playback continues
      } else if (state.screen == Screen::SdList) {
        // Connecting blocks the main loop, which would starve an SD track: drop it
        player.stop();
        playback.loaded = false;
        playback.playing = false;
        boot();  // WiFi back on; artists are still in RAM
      }
      break;
    case 'p':
      if (state.screen == Screen::NowPlaying) {
        if (playback.error != StreamError::None) {
          startTrack(playback.track);  // after an error, `p` retries the track from 0:00
          drawNowPlaying();
          break;
        }
        playback.playing = !playback.playing;
        player.setPaused(!playback.playing);
        drawPlayIcon();
      } else if (playback.loaded) {
        showNowPlaying();
      }
      break;
    case 'g':
      if (state.screen == Screen::TrackList && lib.trackCount) downloadAlbum();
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
  player.setPaused(!wasPlaying);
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
  // Playing but the player stopped: an error, or the track ended
  if (playback.playing && !player.isRunning()) {
    if (player.error() != StreamError::None) {
      playback.error = player.error();  // stop here, no auto-advance: failures stay visible
      playback.playing = false;
      if (state.screen == Screen::NowPlaying) {
        drawPlayIcon();
        drawError();
      }
    } else if (playback.track + 1 < playback.trackCount) {
      startTrack(playback.track + 1);  // auto-advance
      if (state.screen == Screen::NowPlaying) drawNowPlaying();
    } else {
      // End of album: stop paused where the last track ended
      playback.playing = false;
      if (state.screen == Screen::NowPlaying) drawPlayIcon();
    }
  }
  if (state.screen == Screen::NowPlaying && shownMs() / 1000 != drawnSec) drawProgress();
}

void Ui::showList(Screen screen) {
  state.screen = screen;
  // listTop is shared by both lists, so pick an offset that keeps the selection in view
  const uint16_t count = listCount();
  const uint16_t maxTop = count > kVisibleRows ? count - kVisibleRows : 0;
  const uint16_t sel = listSel();
  state.listTop = sel < maxTop ? sel : maxTop;
  drawList();
}

void Ui::showNowPlaying() {
  npReturn = state.screen;
  state.screen = Screen::NowPlaying;
  drawNowPlaying();
}

void Ui::openArtist() {
  state.screen = Screen::AlbumList;
  state.failed = LoadKind::None;
  if (lib.albumsOf != state.artistSel) {
    drawHeader(lib.artists[state.artistSel].name);
    drawListMessage("Loading...", false);
    const FetchResult result = client.fetchAlbums(lib, state.artistSel);
    log_i("getArtist: %s, %u albums", fetchResultName(result), lib.albumCount);
    if (result != FetchResult::Ok) {
      lib.albumCount = 0;
      lib.albumsOf = -1;  // nothing valid loaded: next open fetches again
      state.failed = LoadKind::Albums;
      loadError = result;
    }
    state.albumSel = 0;
  }
  showList(Screen::AlbumList);
}

void Ui::openAlbum() {
  state.screen = Screen::TrackList;
  state.failed = LoadKind::None;
  drawHeader(lib.albums[state.albumSel].title);
  drawListMessage("Loading...", false);
  const FetchResult result = client.fetchTracks(lib, state.albumSel);
  log_i("getAlbum: %s, %u tracks", fetchResultName(result), lib.trackCount);
  if (result != FetchResult::Ok) {
    lib.trackCount = 0;
    state.failed = LoadKind::Tracks;
    loadError = result;
  }
  state.trackSel = 0;
  showList(Screen::TrackList);
}

void Ui::openSd() {
  if (kAudioTask) {
    log_e("SD: not supported in task mode");
    return;
  }
  // The stream can't survive WiFi off, so drop the track instead of letting it fail
  player.stop();
  playback.loaded = false;
  playback.playing = false;
  state.screen = Screen::SdList;
  state.failed = LoadKind::None;
  drawHeader("SD");
  drawListMessage("Loading...", false);
  wifiOff();
  sdLib.count = sdLib.folderCount = 0;
  sdLib.folder[0] = '\0';
  sdLib.mounted = sdMount();
  if (sdLib.mounted) sdScan(sdLib);
  state.sdSel = 0;
  showList(Screen::SdList);
}

void Ui::openSdFolder(const char* folder) {
  char from[kIdLen];
  strlcpy(from, sdLib.folder, sizeof(from));
  strlcpy(sdLib.folder, folder, sizeof(sdLib.folder));
  sdScan(sdLib);
  player.loop();  // scan + redraw together outlast the I2S buffer: top it up in between
  state.sdSel = 0;
  // Going up: keep the folder we came from selected
  for (uint8_t i = 0; i < sdLib.folderCount; i++) {
    if (strcmp(sdLib.files[i].id, from) == 0) state.sdSel = i;
  }
  showList(Screen::SdList);
}

void Ui::downloadAlbum() {
  if (kAudioTask) {
    log_e("download: not supported in task mode");
    return;
  }
  // One TLS connection, the decoder and SD writes are too much at once: playback stops
  player.stop();
  playback.loaded = false;
  playback.playing = false;
  state.screen = Screen::Download;
  state.failed = LoadKind::Download;  // until it's done, `d` retries
  drawDownload(0);
  drawDownloadMessage("Checking card...", "");

  if (!sdMount()) {
    drawDownloadMessage("No SD card", "d: retry  a: back");
    return;
  }
  char folder[kIdLen], dir[kIdLen + 8];
  sdSafeName(lib.albums[state.albumSel].title, folder, sizeof(folder));
  snprintf(dir, sizeof(dir), "%s/%s", kSdMusicDir, folder);
  uint64_t needed = 0;
  for (uint8_t i = 0; i < lib.trackCount; i++) {
    if (!Downloader::saved(lib.tracks[i], i + 1, dir)) {
      needed += downloadBytes(lib.tracks[i].durationSec);
    }
  }
  const uint32_t start = millis();
  const uint64_t free = SD.totalBytes() - SD.usedBytes();
  log_i("download: %s, %u tracks, needs ~%llu KB of %llu KB free (checked in %lu ms)", dir,
        lib.trackCount, needed / 1024, free / 1024, millis() - start);
  if (needed > free) {
    drawDownloadMessage("SD full", "d: retry  a: back");
    return;
  }
  if ((!SD.exists(kSdMusicDir) && !SD.mkdir(kSdMusicDir)) || (!SD.exists(dir) && !SD.mkdir(dir))) {
    log_w("download: can't create %s", dir);
    drawDownloadMessage("SD write failed", "d: retry  a: back");
    return;
  }

  for (uint8_t i = 0; i < lib.trackCount; i++) {
    switch (downloadTrack(i, dir)) {
      case DownloadResult::Ok:
      case DownloadResult::Skipped:
        break;
      case DownloadResult::Cancelled:
        state.failed = LoadKind::None;
        showList(Screen::TrackList);
        return;
      case DownloadResult::Network:
        drawDownloadMessage("Connection lost", "d: retry  a: back");
        return;
      case DownloadResult::SdWrite:
        drawDownloadMessage("SD write failed", "d: retry  a: back");
        return;
    }
  }
  state.failed = LoadKind::None;
  char message[24];
  snprintf(message, sizeof(message), "Saved %u of %u", lib.trackCount, lib.trackCount);
  log_i("download: %s in %lu s", message, (millis() - start) / 1000);
  drawDownloadMessage(message, "a: back");
}

DownloadResult Ui::downloadTrack(uint8_t track, const char* dir) {
  struct Context {
    Ui* ui;
    uint32_t totalBytes;  // estimate
    uint32_t drawnMs;
  } context = {this, downloadBytes(lib.tracks[track].durationSec), millis()};
  drawDownload(track);
  return downloader.track(lib.tracks[track], track + 1, dir, [](void* ctx, uint32_t bytes) {
    Context& c = *static_cast<Context*>(ctx);
    // loop() isn't running, so keys are read here; any other key is dropped
    while (Serial.available()) {
      if (Serial.read() == 'a') return false;
    }
    if (c.totalBytes && millis() - c.drawnMs >= kDlRedrawMs) {
      c.drawnMs = millis();
      const int64_t barW = kScreenW - 2 * kPadX;
      c.ui->lcd.fillRect(kPadX, kDlBarY, min<int64_t>(barW, barW * bytes / c.totalBytes), kNpBarH,
                         kColorAccent);
    }
    return true;
  }, &context);
}

void Ui::drawDownload(uint8_t track) {
  const int16_t textW = kScreenW - 2 * kPadX;
  marquee.text = nullptr;  // update() isn't running to scroll it
  drawHeader("Download");
  lcd.fillRect(0, kHeaderH, kScreenW, kScreenH - kHeaderH, kColorBg);
  lcd.setTextDatum(textdatum_t::top_left);

  char buf[24];
  snprintf(buf, sizeof(buf), "Track %u/%u", track + 1, lib.trackCount);
  lcd.setFont(kFontSub);
  lcd.setTextColor(kColorTextDim);
  lcd.drawString(buf, kPadX, kNpTrackNoY);
  drawTruncated(lib.albums[state.albumSel].title, kPadX, kNpAlbumY, textW);
  lcd.setTextDatum(textdatum_t::top_center);
  lcd.drawString("a: cancel", kScreenW / 2, kDlHintY);
  lcd.setTextDatum(textdatum_t::top_left);

  lcd.setFont(kFontHeader);
  lcd.setTextColor(kColorText);
  drawTruncated(lib.tracks[track].title, kPadX, kNpTitleY, textW);
  lcd.fillRect(kPadX, kDlBarY, textW, kNpBarH, kColorTrack);
}

void Ui::drawDownloadMessage(const char* message, const char* hint) {
  log_i("download: \"%s\"", message);
  lcd.fillRect(0, kDlBarY - 10, kScreenW, kScreenH - kDlBarY + 10, kColorBg);
  lcd.setTextDatum(textdatum_t::top_center);
  lcd.setFont(kFontTitle);
  lcd.setTextColor(kColorText);
  lcd.drawString(message, kScreenW / 2, kDlBarY);
  lcd.setFont(kFontSub);
  lcd.setTextColor(kColorTextDim);
  lcd.drawString(hint, kScreenW / 2, kDlHintY);
  lcd.setTextDatum(textdatum_t::top_left);
}

bool Ui::listFailed() const {
  return (state.screen == Screen::AlbumList && state.failed == LoadKind::Albums) ||
         (state.screen == Screen::TrackList && state.failed == LoadKind::Tracks);
}

void Ui::drawListMessage(const char* message, bool retry) {
  marquee.text = nullptr;
  lcd.fillRect(0, kHeaderH, kScreenW, kScreenH - kHeaderH, kColorBg);
  const int16_t cy = kListTop + (kScreenH - kListTop) / 2;
  lcd.setTextDatum(textdatum_t::middle_center);
  lcd.setFont(kFontTitle);
  lcd.setTextColor(kColorText);
  lcd.drawString(message, kScreenW / 2, cy);
  if (retry) {
    lcd.setFont(kFontSub);
    lcd.setTextColor(kColorTextDim);
    lcd.drawString("d: retry  a: back", kScreenW / 2, cy + 28);
  }
}

void Ui::loadAlbum() {
  strlcpy(playback.albumTitle, lib.albums[state.albumSel].title, sizeof(playback.albumTitle));
  playback.fromSd = false;
  playback.trackCount = lib.trackCount;
  memcpy(playback.tracks, lib.tracks, lib.trackCount * sizeof(Track));
  playback.loaded = true;
}

void Ui::loadSd() {
  strlcpy(playback.sdFolder, sdLib.folder, sizeof(playback.sdFolder));
  toAscii(sdLib.folder[0] ? sdLib.folder : "SD", playback.albumTitle, sizeof(playback.albumTitle));
  playback.fromSd = true;
  playback.trackCount = sdLib.count - sdLib.folderCount;
  memcpy(playback.tracks, sdLib.files + sdLib.folderCount, playback.trackCount * sizeof(Track));
  playback.loaded = true;
}

uint32_t Ui::shownMs() const {
  const uint32_t totalMs = playback.tracks[playback.track].durationSec * 1000UL;
  const uint32_t posMs = player.positionMs();
  return totalMs ? min(posMs, totalMs) : posMs;  // Navidrome durations are rounded; SD has none
}

void Ui::startTrack(uint8_t track) {
  playback.track = track;
  playback.playing = true;
  playback.error = StreamError::None;
  log_i("track %u/%u: %s", track + 1, playback.trackCount, playback.tracks[track].title);
  if (playback.fromSd) {
    char path[96];  // "/music/" + folder + "/" + file, 39 chars each
    snprintf(path, sizeof(path), "%s/%s%s%s", kSdMusicDir, playback.sdFolder,
             playback.sdFolder[0] ? "/" : "", playback.tracks[track].id);
    player.playFile(path);
    return;
  }
  // ponytail: blocks ~2s (TLS + server transcode start). A failure is picked up by update().
  player.play(playback.tracks[track].id, playback.tracks[track].durationSec);
}

uint16_t Ui::listCount() const {
  switch (state.screen) {
    case Screen::ArtistList: return lib.artistCount;
    case Screen::AlbumList: return lib.albumCount;
    case Screen::TrackList: return lib.trackCount;
    case Screen::SdList: return sdLib.count;
    default: return 0;
  }
}

uint16_t Ui::listSel() const {
  switch (state.screen) {
    case Screen::ArtistList: return state.artistSel;
    case Screen::AlbumList: return state.albumSel;
    case Screen::TrackList: return state.trackSel;
    case Screen::SdList: return state.sdSel;
    default: return 0;
  }
}

void Ui::setListSel(uint16_t sel) {
  switch (state.screen) {
    case Screen::ArtistList: state.artistSel = sel; break;
    case Screen::AlbumList: state.albumSel = sel; break;
    case Screen::TrackList: state.trackSel = sel; break;
    case Screen::SdList: state.sdSel = sel; break;
    default: break;
  }
}

void Ui::moveSelection(int8_t delta) {
  if (state.screen == Screen::NowPlaying || state.screen == Screen::Status) return;
  const uint16_t prev = listSel();
  const int32_t next = prev + delta;
  if (next < 0 || next >= listCount()) return;  // no wrap-around

  setListSel(next);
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
  const char* header = "Artists";
  if (state.screen == Screen::AlbumList && lib.albumsOf >= 0) {
    header = lib.artists[lib.albumsOf].name;
  } else if (state.screen == Screen::AlbumList) {
    header = lib.artists[state.artistSel].name;  // load failed: nothing loaded yet
  } else if (state.screen == Screen::TrackList) {
    header = lib.albums[state.albumSel].title;
  } else if (state.screen == Screen::SdList) {
    header = sdLib.folder[0] ? sdLib.folder : "SD";
  }
  drawHeader(header);
  if (listFailed()) {
    drawListMessage(errorMessage(loadError), true);
    return;
  }
  if (state.screen == Screen::SdList && !sdLib.count) {
    drawListMessage(!sdLib.mounted ? "No SD card" : sdLib.folder[0] ? "No MP3 here" : "No MP3 in /music", true);
    return;
  }
  // Each row paints its own background, so only the area below the last row is cleared (no flicker)
  const uint16_t count = listCount();
  uint16_t i = state.listTop;
  for (; i < count && i < state.listTop + kVisibleRows; i++) drawRow(i);
  const int16_t bottom = kListTop + (i - state.listTop) * kRowH;
  lcd.fillRect(0, bottom, kScreenW, kScreenH - bottom, kColorBg);
}

void Ui::drawRow(uint16_t index) {
  const char* title;
  const char* sub;
  char subBuf[24];
  if (state.screen == Screen::ArtistList) {
    const Artist& artist = lib.artists[index];
    snprintf(subBuf, sizeof(subBuf), "%u album%s", artist.albumCount,
             artist.albumCount == 1 ? "" : "s");
    title = artist.name;
    sub = subBuf;
  } else if (state.screen == Screen::AlbumList) {
    const Album& album = lib.albums[index];
    if (album.year) snprintf(subBuf, sizeof(subBuf), "%u", album.year);
    else subBuf[0] = '\0';
    title = album.title;
    sub = subBuf;
  } else if (state.screen == Screen::SdList && index < sdLib.folderCount) {
    title = sdLib.files[index].title;
    sub = "Folder";
  } else {
    const Track& track = state.screen == Screen::SdList ? sdLib.files[index] : lib.tracks[index];
    char time[8] = "--:--";  // SD files have no known duration
    if (track.durationSec) formatTime(time, sizeof(time), track.durationSec);
    snprintf(subBuf, sizeof(subBuf), "%u. %s",
             index + 1 - (state.screen == Screen::SdList ? sdLib.folderCount : 0), time);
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
  drawError();
  drawProgress();
}

void Ui::drawError() {
  lcd.fillRect(0, kNpErrorY, kScreenW, 16, kColorBg);
  if (playback.error == StreamError::None) return;
  char buf[32];
  snprintf(buf, sizeof(buf), "Error: %s", streamErrorName(playback.error));
  lcd.setFont(kFontSub);
  lcd.setTextColor(kColorError);
  lcd.setTextDatum(textdatum_t::top_center);
  lcd.drawString(buf, kScreenW / 2, kNpErrorY);
  lcd.setTextDatum(textdatum_t::top_left);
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
  const uint32_t posMs = shownMs();
  const int16_t fillW = totalMs ? (int64_t)barW * posMs / totalMs : 0;
  drawnSec = posMs / 1000;

  // Bar + times are drawn off-screen in a strip sprite, then pushed at once (no flicker)
  progressStrip.fillScreen(kColorBg);
  progressStrip.fillRect(kPadX, 0, fillW, kNpBarH, kColorAccent);
  progressStrip.fillRect(kPadX + fillW, 0, barW - fillW, kNpBarH, kColorTrack);

  char elapsed[8], total[8] = "--:--";  // SD files have no known duration
  formatTime(elapsed, sizeof(elapsed), drawnSec);
  if (track.durationSec) formatTime(total, sizeof(total), track.durationSec);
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
