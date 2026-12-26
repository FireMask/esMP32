#pragma once

#include <stdint.h>

#include <LovyanGFX.hpp>

#include "Downloader.h"
#include "Library.h"
#include "NavidromeClient.h"
#include "Playback.h"
#include "SdLibrary.h"
#include "UiState.h"

class AudioPlayer;
class Display;

// Horizontal scroll of one title too wide for the screen (selected row or Now Playing title)
struct Marquee {
  const char* text = nullptr;  // nullptr = inactive
  int16_t y = 0;
  int16_t textW = 0;
  int16_t offset = 0;          // px scrolled
  uint16_t fg = 0;
  uint16_t bg = 0;
  uint32_t nextStepMs = 0;
};

class Ui {
public:
  Ui(Display& lcd, AudioPlayer& player);
  void begin();  // connect and draw the first screen (blocks during boot)
  void handleKey(char key);
  void update();  // call every loop(): advances playback, repaints what changed

private:
  // Artist, album, track and SD lists share the same list logic, picked by state.screen
  uint16_t listCount() const;
  uint16_t listSel() const;
  void setListSel(uint16_t sel);
  void moveSelection(int8_t delta);
  // WiFi connect, then the artist list (fetched only if not in RAM); on failure shows the error
  // with retry. Also the way back from the SD screen.
  void boot();
  void showStatus(const char* message, bool retry);
  void showList(Screen screen);  // switch to a list screen, keeping its selection in view
  void showNowPlaying();
  void openArtist();  // album list of the selected artist; fetches unless already loaded
  void openAlbum();   // track list of the selected album; always fetches
  void openSd();      // stop any stream, WiFi off, mount and scan the card, SD list
  void openSdFolder(const char* folder);  // scan and list one folder of the card, "" = /music
  // Save the browsed album to /music/<album>/, skipping what's there. Blocks until it's done,
  // fails, or `a` cancels.
  void downloadAlbum();
  DownloadResult downloadTrack(uint8_t track, const char* dir);  // one track, with its progress
  void drawDownload(uint8_t track);
  // Replaces the progress bar; hint goes below in small text
  void drawDownloadMessage(const char* message, const char* hint);
  bool listFailed() const;  // the current list's load failed and shows "d: retry"
  void drawListMessage(const char* message, bool retry);  // centered in the list area
  void loadAlbum();  // copy the browsed album (lib.tracks) into playback
  void loadSd();     // copy the open SD folder's files into playback
  void startTrack(uint8_t track);  // play a track of the copied album or SD list from 0:00
  uint32_t shownMs() const;  // position for display: clamped to the total, when there is one
  void skipTrack(int8_t delta);  // n / b: stays within the album

  void drawHeader(const char* title);
  void drawList();
  void drawRow(uint16_t index);
  void drawNowPlaying();
  void drawPlayIcon();
  void drawError();  // error line under the play icon, blank when there's no error
  void drawProgress();
  // Scroll text in the title line at y if it's wider than the screen; otherwise stop any marquee
  void startMarquee(const char* text, const lgfx::IFont* font, int16_t y, uint16_t fg,
                    uint16_t bg);
  void drawMarquee();
  // Draw text clipped to maxW, ending in "..." when it doesn't fit
  void drawTruncated(const char* text, int16_t x, int16_t y, int16_t maxW);

  Display& lcd;
  AudioPlayer& player;
  UiState state;
  Playback playback;
  NavidromeClient client;
  Downloader downloader;
  FetchResult loadError = FetchResult::Ok;  // why the failed list load failed
  Library lib;
  SdLibrary sdLib;
  Screen npReturn = Screen::TrackList;  // where `a` on Now Playing goes back to
  lgfx::LGFX_Sprite progressStrip;  // progress bar + times, pushed as one strip
  uint32_t drawnSec = 0;            // elapsed second currently on screen
  lgfx::LGFX_Sprite marqueeStrip;   // one title line, pushed as one strip
  Marquee marquee;
};
