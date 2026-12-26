#pragma once

#include <ArduinoJson.h>

#include "FetchResult.h"
#include "Library.h"

// HTTPS + Subsonic token auth against the server in secrets.h; each call blocks until done
class NavidromeClient {
public:
  FetchResult fetchArtists(Library& lib);                  // getArtists: fills lib.artists
  FetchResult fetchAlbums(Library& lib, uint16_t artist);  // getArtist: fills lib.albums
  FetchResult fetchTracks(Library& lib, uint8_t album);    // getAlbum: fills lib.tracks
  // Builds https://<server>/rest/stream.view?<auth>&id=..&format=mp3&maxBitRate=.. into out;
  // fresh salt per call. Logs it with token and salt masked. False if it doesn't fit.
  bool streamUrl(const char* trackId, uint16_t maxBitRate, char* out, size_t outLen);

private:
  // GET /rest/<endpoint>?<auth>&<query>, parsed through filter into doc. Ok only when the
  // Subsonic status is "ok"; the filter must keep subsonic-response.status and error.code.
  FetchResult get(const char* endpoint, const char* query, JsonDocument& filter,
                  JsonDocument& doc);
};
