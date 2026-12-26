#pragma once

#include <stdint.h>

#include "DownloadResult.h"
#include "NavidromeClient.h"
#include "Track.h"

// Saves Navidrome tracks to the SD card. The card must be mounted and WiFi connected.
class Downloader {
public:
  // Called after every block with the track's bytes so far; false = cancel
  using Progress = bool (*)(void* ctx, uint32_t bytes);

  // Blocks until the track is saved as <dir>/<NN> - <title>.mp3, or fails. The data goes to a
  // .part file, renamed only once complete and deleted on any failure. Skipped = already there.
  DownloadResult track(const Track& t, uint8_t number, const char* dir, Progress cb, void* ctx);

  // True if the track is already in dir, complete
  static bool saved(const Track& t, uint8_t number, const char* dir);

private:
  // Downloads the track into path; Ok only if the whole body reached the card
  DownloadResult fetch(const char* trackId, const char* path, Progress cb, void* ctx);

  NavidromeClient client;  // stateless: only builds the stream URL
};
