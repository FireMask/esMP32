#include "NavidromeClient.h"

#include <HTTPClient.h>
#include <MD5Builder.h>
#include <WiFi.h>
#include <esp_random.h>
#include <stdio.h>
#include <string.h>

#include "Ascii.h"
#include "WaitingTlsClient.h"
#include "secrets.h"

namespace {

constexpr uint32_t kTimeoutMs = 10000;
constexpr size_t kUrlLen = 320;
constexpr int kSubsonicWrongCredentials = 40;

// Subsonic token auth: s = random salt, t = md5(password + salt) as lowercase hex
// salt needs 9 bytes, token 33
void makeAuth(char* salt, char* token) {
  snprintf(salt, 9, "%08lx", (unsigned long)esp_random());
  MD5Builder md5;
  md5.begin();
  md5.add(kNavidromePass);
  md5.add(salt);
  md5.calculate();
  md5.getChars(token);
}

// https://<server>/rest/<endpoint>?<auth>&<query>; false if it doesn't fit in out
bool buildUrl(const char* endpoint, const char* query, char* out, size_t outLen) {
  char salt[9], token[33];
  makeAuth(salt, token);
  // ponytail: user is not URL-encoded; fine for plain usernames, encode if it ever has & or spaces
  const int n = snprintf(out, outLen, "%s/rest/%s?u=%s&t=%s&s=%s&v=1.16.1&c=esMP32&f=json%s%s",
                         kNavidromeUrl, endpoint, kNavidromeUser, token, salt,
                         *query ? "&" : "", query);
  if (n < 0 || (size_t)n >= outLen) {
    log_e("%s: URL too long", endpoint);
    return false;
  }
  return true;
}

}  // namespace

bool NavidromeClient::streamUrl(const char* trackId, uint16_t maxBitRate, char* out,
                                size_t outLen) {
  char query[48 + kIdLen];
  snprintf(query, sizeof(query), "id=%s&format=mp3&maxBitRate=%u", trackId, maxBitRate);
  if (!buildUrl("stream.view", query, out, outLen)) return false;
  log_i("stream URL: %s/rest/stream.view?u=%s&t=***&s=***&%s", kNavidromeUrl, kNavidromeUser,
        query);  // token and salt never logged
  return true;
}

FetchResult NavidromeClient::fetchArtists(Library& lib) {
  JsonDocument filter;
  filter["subsonic-response"]["status"] = true;
  filter["subsonic-response"]["error"]["code"] = true;
  JsonObject f = filter["subsonic-response"]["artists"]["index"][0]["artist"].add<JsonObject>();
  f["id"] = true;
  f["name"] = true;
  f["albumCount"] = true;

  JsonDocument doc;
  const FetchResult result = get("getArtists", "", filter, doc);
  if (result != FetchResult::Ok) return result;

  // Artists come grouped by index letter, already sorted A-Z by Navidrome
  lib.artistCount = 0;
  uint16_t dropped = 0;
  for (JsonObject index : doc["subsonic-response"]["artists"]["index"].as<JsonArray>()) {
    for (JsonObject a : index["artist"].as<JsonArray>()) {
      const char* id = a["id"] | "";
      if (!*id || strlen(id) >= kIdLen) {
        log_w("getArtists: skipping artist with bad id \"%s\"", id);
        continue;
      }
      if (lib.artistCount >= kMaxArtists) {
        dropped++;
        continue;
      }
      Artist& artist = lib.artists[lib.artistCount++];
      strlcpy(artist.id, id, sizeof(artist.id));
      toAscii(a["name"] | "", artist.name, sizeof(artist.name));
      artist.albumCount = a["albumCount"] | 0;
    }
  }
  if (dropped) log_w("getArtists: cap %u reached, dropped %u", kMaxArtists, dropped);
  return FetchResult::Ok;
}

FetchResult NavidromeClient::fetchAlbums(Library& lib, uint16_t artist) {
  JsonDocument filter;
  filter["subsonic-response"]["status"] = true;
  filter["subsonic-response"]["error"]["code"] = true;
  JsonObject f = filter["subsonic-response"]["artist"]["album"].add<JsonObject>();
  f["id"] = true;
  f["name"] = true;
  f["year"] = true;

  char query[8 + kIdLen];
  snprintf(query, sizeof(query), "id=%s", lib.artists[artist].id);
  JsonDocument doc;
  const FetchResult result = get("getArtist", query, filter, doc);
  if (result != FetchResult::Ok) return result;

  lib.albumCount = 0;
  uint16_t dropped = 0;
  for (JsonObject a : doc["subsonic-response"]["artist"]["album"].as<JsonArray>()) {
    const char* id = a["id"] | "";
    if (!*id || strlen(id) >= kIdLen) {
      log_w("getArtist: skipping album with bad id \"%s\"", id);
      continue;
    }
    if (lib.albumCount >= kMaxAlbums) {
      dropped++;
      continue;
    }
    Album& album = lib.albums[lib.albumCount++];
    strlcpy(album.id, id, sizeof(album.id));
    toAscii(a["name"] | "", album.title, sizeof(album.title));
    album.year = a["year"] | 0;
  }
  if (dropped) log_w("getArtist: cap %u reached, dropped %u", kMaxAlbums, dropped);
  lib.albumsOf = artist;
  return FetchResult::Ok;
}

FetchResult NavidromeClient::fetchTracks(Library& lib, uint8_t album) {
  JsonDocument filter;
  filter["subsonic-response"]["status"] = true;
  filter["subsonic-response"]["error"]["code"] = true;
  JsonObject f = filter["subsonic-response"]["album"]["song"].add<JsonObject>();
  f["id"] = true;
  f["title"] = true;
  f["artist"] = true;
  f["duration"] = true;

  char query[8 + kIdLen];
  snprintf(query, sizeof(query), "id=%s", lib.albums[album].id);
  JsonDocument doc;
  const FetchResult result = get("getAlbum", query, filter, doc);
  if (result != FetchResult::Ok) return result;

  // Songs come in disc/track order from Navidrome
  lib.trackCount = 0;
  uint16_t dropped = 0;
  for (JsonObject s : doc["subsonic-response"]["album"]["song"].as<JsonArray>()) {
    const char* id = s["id"] | "";
    if (!*id || strlen(id) >= kIdLen) {
      log_w("getAlbum: skipping song with bad id \"%s\"", id);
      continue;
    }
    if (lib.trackCount >= kMaxTracks) {
      dropped++;
      continue;
    }
    Track& track = lib.tracks[lib.trackCount++];
    strlcpy(track.id, id, sizeof(track.id));
    toAscii(s["title"] | "", track.title, sizeof(track.title));
    toAscii(s["artist"] | "", track.artist, sizeof(track.artist));
    track.durationSec = s["duration"] | 0;
  }
  if (dropped) log_w("getAlbum: cap %u reached, dropped %u", kMaxTracks, dropped);
  return FetchResult::Ok;
}

FetchResult NavidromeClient::get(const char* endpoint, const char* query, JsonDocument& filter,
                                 JsonDocument& doc) {
  if (WiFi.status() != WL_CONNECTED) return FetchResult::NoWifi;

  char url[kUrlLen];
  if (!buildUrl(endpoint, query, url, sizeof(url))) return FetchResult::Network;

  WaitingTlsClient tls;
  tls.useBuiltinCACertBundle();  // Mozilla root CAs compiled into the core: real validation
  HTTPClient http;
  http.useHTTP10(true);  // no chunked encoding, so the body streams straight into ArduinoJson
  http.setConnectTimeout(kTimeoutMs);
  http.setTimeout(kTimeoutMs);
  if (!http.begin(tls, url)) return FetchResult::Network;

  const int status = http.GET();
  if (status < 0) {
    log_w("%s: request failed (%s)", endpoint, http.errorToString(status).c_str());
    http.end();
    return FetchResult::Network;
  }
  if (status != 200) {
    log_w("%s: HTTP %d", endpoint, status);
    http.end();
    return FetchResult::BadResponse;
  }

  const DeserializationError err =
      deserializeJson(doc, tls, DeserializationOption::Filter(filter));
  http.end();
  if (err) {
    log_w("%s: JSON %s", endpoint, err.c_str());
    return FetchResult::BadResponse;
  }

  JsonObject resp = doc["subsonic-response"];
  if (strcmp(resp["status"] | "", "ok") == 0) return FetchResult::Ok;
  const int code = resp["error"]["code"] | -1;
  log_w("%s: Subsonic error %d", endpoint, code);
  return code == kSubsonicWrongCredentials ? FetchResult::Auth : FetchResult::BadResponse;
}
