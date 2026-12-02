#include "NavidromeClient.h"

#include <HTTPClient.h>
#include <MD5Builder.h>
#include <NetworkClientSecure.h>
#include <WiFi.h>
#include <esp_random.h>
#include <stdio.h>
#include <string.h>

#include "Ascii.h"
#include "secrets.h"

namespace {

constexpr uint32_t kTimeoutMs = 10000;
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

}  // namespace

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

FetchResult NavidromeClient::get(const char* endpoint, const char* query, JsonDocument& filter,
                                 JsonDocument& doc) {
  if (WiFi.status() != WL_CONNECTED) return FetchResult::NoWifi;

  char salt[9], token[33];
  makeAuth(salt, token);
  char url[320];
  // ponytail: user is not URL-encoded; fine for plain usernames, encode if it ever has & or spaces
  snprintf(url, sizeof(url), "%s/rest/%s?u=%s&t=%s&s=%s&v=1.16.1&c=esMP32&f=json%s%s",
           kNavidromeUrl, endpoint, kNavidromeUser, token, salt, *query ? "&" : "", query);

  NetworkClientSecure tls;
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
      deserializeJson(doc, http.getStream(), DeserializationOption::Filter(filter));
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
