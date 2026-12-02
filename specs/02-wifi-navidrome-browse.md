# SPEC 02 — WiFi and Navidrome browse

> **Status:** Implemented
> **Depends on:** SPEC 01
> **Date:** 2026-12-01
> **Objective:** Replace the fake library with the real Navidrome library over HTTPS, browsed Artist → Album → Track, keeping SPEC 01's simulated playback.

## Scope

**In:**

- WiFi connection at boot, with automatic reconnect if it drops.
- Credentials in `include/secrets.h` (gitignored): WiFi SSID and password, Navidrome base URL, user and password. `include/secrets.example.h` is committed with placeholders.
- HTTPS to Navidrome, with the certificate validated against the Mozilla root CA bundle already compiled into the Arduino core.
- Subsonic token auth: `t = md5(password + salt)` with a fresh random salt per request, `f=json`, a fixed client name `c=esMP32`.
- Three Subsonic endpoints:
  - `getArtists`: full artist list, fetched once at boot.
  - `getArtist`: one artist's albums, fetched on open and kept until another artist is opened.
  - `getAlbum`: one album's tracks, fetched on every open.
- JSON parsed with ArduinoJson filters, so only the needed fields reach RAM.
- Fixed-size storage: 300 artists, 50 albums per artist, 64 tracks per album, names cut to 48 chars. Above a cap, only the first N show and Serial logs a warning.
- Accented Latin letters converted to ASCII (á→a, ñ→n, ü→u). Any other non-ASCII character shows as `?`.
- New Artist list screen before the Album list:
  - Artist row: name, with "N albums" underneath.
  - Album list: header = artist name; each row shows the title, with the year underneath (blank if none).
  - Track list: unchanged from SPEC 01.
- Same keys as SPEC 01. `d` goes deeper (artist → albums → tracks → play). `a` goes back one level. `a` on Now Playing returns to the screen Now Playing was opened from (SPEC 01 always returned to the playing album's track list).
- The playing album's tracks are copied into `Playback`, so browsing elsewhere doesn't affect `n` / `b` / auto-advance.
- Now Playing shows the song's own artist from Navidrome.
- Simulated playback from SPEC 01 kept unchanged, using real track durations.
- Status screens:
  - At boot: "Connecting WiFi...", then "Loading artists...".
  - When opening an artist or album: "Loading..." in the list area.
  - On failure: "No WiFi", "Server unreachable", "Auth failed" or "Bad response". At boot it is a status screen with "d: retry". In a list it replaces the rows with "d: retry  a: back".
- `FakeLibrary` removed.

**Out of scope (for future specs):**

- Real audio (I2S DAC, MP3 streaming).
- SD card: caching, downloads, offline library.
- Runtime credential entry (Serial or captive portal), NVS storage.
- Physical push buttons.
- Jump-to-letter, search, playlists, starred/favorites, genres.
- Custom fonts with real accent support.
- Album art.
- Disc headers on multi-disc albums.
- Cloudflare Access / service tokens.
- Scrobbling or reporting plays to Navidrome.

## Data model

```cpp
// include/secrets.h — gitignored; include/secrets.example.h committed with placeholders
constexpr const char* kWifiSsid = "...";
constexpr const char* kWifiPass = "...";
constexpr const char* kNavidromeUrl = "https://...";  // base URL, no trailing slash
constexpr const char* kNavidromeUser = "...";
constexpr const char* kNavidromePass = "...";

// include/StorageLimits.h — fixed capacities, all storage static (no heap)
constexpr uint16_t kMaxArtists = 300;
constexpr uint8_t kMaxAlbums = 50;   // per artist
constexpr uint8_t kMaxTracks = 64;   // per album
constexpr size_t kIdLen = 40;        // Navidrome ids are 22–32 chars, + NUL
constexpr size_t kNameLen = 48;      // ASCII after conversion, cut to fit, + NUL

// include/Artist.h
struct Artist {
  char id[kIdLen];
  char name[kNameLen];
  uint16_t albumCount;
};

// include/Album.h — replaces SPEC 01's Album
struct Album {
  char id[kIdLen];
  char title[kNameLen];
  uint16_t year;  // 0 = unknown, shown blank
};

// include/Track.h — replaces SPEC 01's Track
struct Track {
  char id[kIdLen];  // kept for the streaming spec
  char title[kNameLen];
  char artist[kNameLen];  // the song's own artist
  uint16_t durationSec;
};

// include/Library.h — what is currently loaded for browsing
class Library {
public:
  Artist artists[kMaxArtists];
  uint16_t artistCount = 0;

  Album albums[kMaxAlbums];
  uint8_t albumCount = 0;
  int16_t albumsOf = -1;  // artist index the albums belong to, -1 = none loaded

  Track tracks[kMaxTracks];
  uint8_t trackCount = 0;
};

// include/FetchResult.h (plus fetchResultName() for logs)
enum class FetchResult : uint8_t { Ok, NoWifi, Network, Auth, BadResponse };

// include/NavidromeClient.h — HTTPS + token auth; each call blocks until done
class NavidromeClient {
public:
  FetchResult fetchArtists(Library& lib);                 // getArtists
  FetchResult fetchAlbums(Library& lib, uint16_t artist); // getArtist
  FetchResult fetchTracks(Library& lib, uint8_t album);   // getAlbum
private:
  // GET /rest/<endpoint> with auth, parsed through filter; Ok only when Subsonic status is "ok"
  FetchResult get(const char* endpoint, const char* query, JsonDocument& filter,
                  JsonDocument& doc);
};

// include/WifiLink.h — connect with auto-reconnect; returns at once if already connected.
// Not Wifi.h: Windows paths are case-insensitive and it would shadow the core's WiFi.h.
bool wifiConnect(uint32_t timeoutMs);

// include/Ascii.h — UTF-8 → ASCII: accented Latin letters lose the accent, others become '?'
void toAscii(const char* utf8, char* out, size_t outSize);
bool toAsciiSelfCheck();  // fixed samples, run at boot

// include/Screen.h — changed
enum class Screen : uint8_t { Status, ArtistList, AlbumList, TrackList, NowPlaying };

// include/LoadKind.h — what a pending or failed load was, so "d: retry" knows what to repeat
enum class LoadKind : uint8_t { None, Artists, Albums, Tracks };

// include/UiState.h — changed
struct UiState {
  Screen screen = Screen::Status;
  uint16_t artistSel = 0;
  uint8_t albumSel = 0;
  uint8_t trackSel = 0;
  uint16_t listTop = 0;              // widened: the artist list can pass 255
  LoadKind failed = LoadKind::None;  // set while an error with "d: retry" is shown
};

// include/Playback.h — changed: owns a copy of the playing album
struct Playback {
  bool loaded = false;  // replaces album = -1
  char albumTitle[kNameLen];
  Track tracks[kMaxTracks];
  uint8_t trackCount = 0;
  uint8_t track = 0;
  bool playing = false;
  uint32_t posMs = 0;
  uint32_t lastTickMs = 0;
};
```

Conventions:

- All storage is static (globals or class members), sized by `StorageLimits.h`. RAM: `Library` ~41 KB, plus the `Playback` copy ~9 KB.
- Subsonic request params: `u`, `t`, `s` (salt: 8 random hex chars from `esp_random()`), `v=1.16.1`, `c=esMP32`, `f=json`.
- `Auth` = Subsonic error code 40 (wrong username or password). `Network` = WiFi up but the request failed or timed out (10 s). `BadResponse` = HTTP not 200, or JSON that won't parse or is missing fields.
- Over a cap: keep the first N and log `log_w` with the dropped count.
- Removed: `include/FakeLibrary.h`, `src/FakeLibrary.cpp`.
- `StorageLimits.h`, not `Limits.h`: on Windows' case-insensitive paths it would shadow the system `<limits.h>` and break mbedtls.
- Token MD5 via the core's `MD5Builder`. Requests use HTTP/1.0 so the body is not chunked and streams straight into ArduinoJson.
- `-DCORE_DEBUG_LEVEL=3` in `platformio.ini`, so `log_i` / `log_w` reach Serial.
- WiFi disconnect / got-IP events are logged.

## Implementation plan

1. **WiFi and status screen.**
   - Add `include/secrets.h` (gitignored) and `include/secrets.example.h`, and add `include/secrets.h` to `.gitignore`.
   - Add `Screen::Status` and a status screen that shows one centered message.
   - At boot, show "Connecting WiFi..." and connect with auto-reconnect on. On success, go to the fake album list as today. On a 15 s timeout, show "No WiFi" and "d: retry".
   - Manual test: Serial logs the IP and the fake UI works. With a wrong SSID, the error shows and `d` retries.
2. **`Playback` owns a copy of the playing album.**
   - Add `StorageLimits.h` (needed by `Track`). Rewrite `Track` as in the data model and adapt `FakeLibrary` to it.
   - `d` on a track copies the album title and tracks into `Playback`. Now Playing, `n` / `b` and auto-advance read only from `Playback`.
   - Now Playing shows `track.artist`.
   - Manual test: play a track, then browse into another album. `n` / `b` and auto-advance still follow the playing album.
3. **`toAscii`.**
   - Add `include/Ascii.h` and `src/Ascii.cpp`, plus a boot self-check over fixed samples (`"Café"`, `"Niño"`, `"Björk"`, an emoji). Serial prints `toAscii ok` or the first failing input.
   - Manual test: `toAscii ok` at boot.
4. **HTTPS and token auth.**
   - Use the Mozilla CA bundle already compiled into the core (`useBuiltinCACertBundle()`, `CONFIG_MBEDTLS_CERTIFICATE_BUNDLE_DEFAULT_FULL`) and add `NavidromeClient` with a request helper (URL, salt, token, 10 s timeout).
   - `fetchArtists` sends `getArtists` and maps the reply to `FetchResult` without parsing artists yet. It's called at boot after WiFi and the result is logged.
   - Manual test: Serial shows `Ok`. With a wrong password in `secrets.h` it shows `Auth`.
5. **Parse artists into `Library`.**
   - Add `Artist.h` and `Library.h`. `fetchArtists` fills `lib.artists` through an ArduinoJson filter and `toAscii`, applying the cap.
   - Manual test: Serial prints the artist count and the first 10 names, with no `?` for common accented letters.
6. **Artist list screen.**
   - Boot goes WiFi → "Loading artists..." → artist list. Rows show the name and "N albums" underneath.
   - `listTop` is widened to `uint16_t`. A failed load shows the error and `d: retry`.
   - Temporary bridge: `d` on an artist opens the fake album list, and `a` returns.
   - Manual test: scroll the full artist list. Wrong password → "Auth failed", and `d` retries.
7. **`fetchAlbums` / `fetchTracks` in the client.**
   - Rewrite `Album` as in the data model. Add `fetchAlbums` (`getArtist`) and `fetchTracks` (`getAlbum`) into `Library`, with caps and `toAscii`.
   - The UI still uses the fake library through its own type (`FakeAlbum`) for this step.
   - Manual test: a temporary boot log prints the first artist's albums and the first album's tracks.
8. **Real album and track lists, fake library removed.**
   - Album list: header = artist name, rows show the title and the year. Track list as in SPEC 01. Both read from `Library`.
   - Opening shows "Loading..." in the list area. On failure: the error, `d: retry`, and `a` goes back.
   - `d` on a track copies it into `Playback`. Delete `FakeLibrary`, the temporary bridge and the boot dumps.
   - Manual test: artist → album → track → play, then browse elsewhere while it plays.
9. **WiFi drop.**
   - Any fetch made without WiFi returns `NoWifi` and shows "No WiFi", `d: retry`. Simulated playback keeps running. WiFi disconnect / reconnect events are logged.
   - Manual test: switch the access point off and open an album, and the error shows. Switch it back on, `d` retries and the album loads.

Each step builds and flashes on its own.

## Acceptance criteria

- [x] `pio run` builds with no errors, and `include/secrets.h` is not tracked by git.
- [x] `git grep` for the server hostname finds nothing in the repo.
- [x] At boot the screen shows "Connecting WiFi...", then "Loading artists...", then the artist list.
- [x] The artist list count matches Navidrome's web UI (or equals 300 with a `log_w` if the library is bigger).
- [x] Each artist row shows the name and "N albums", and N matches Navidrome.
- [x] `d` on an artist shows "Loading...", then that artist's albums, with the artist name in the header and the year (or blank) under each title.
- [x] `d` on an album shows "Loading...", then its tracks in disc/track order with correct durations.
- [x] `a` goes back one level at a time (tracks → albums → artists) with the previous selection still highlighted, and does not fetch again.
- [x] `d` on a track opens Now Playing with the correct title, song artist, album, track N/M and total time.
- [x] While a track plays, browsing into another artist and album does not change Now Playing, and `n` / `b` / auto-advance stay on the playing album.
- [x] Titles with accented Latin letters show without the accent (e.g. "Cafe"), and other non-ASCII characters show as `?`.
- [x] A wrong WiFi SSID shows "No WiFi", `d: retry`. After fixing and reflashing, boot reaches the artist list.
- [x] A wrong Navidrome password shows "Auth failed", `d: retry`.
- [x] With the access point off, opening an album shows "No WiFi", `d: retry`, and simulated playback keeps advancing. Switching it back on and pressing `d` loads the album.
- [x] Serial logs no TLS certificate error, and the connection fails if `useBuiltinCACertBundle()` is removed (validation is real, not skipped).
- [x] Free heap reported over Serial after the artist list loads is at least 150 KB.
- [x] `FakeLibrary.h` / `FakeLibrary.cpp` no longer exist.

## Decisions

- **Yes:** Credentials in a gitignored `include/secrets.h`. Smallest option, matches `docs/conventions.md`, keeps the server URL out of a public repo.
- **No:** Runtime credential entry (Serial, captive portal, NVS). More code and UI. Own spec if needed.
- **Yes:** HTTPS validated with the Mozilla CA bundle already compiled into the Arduino core. Cloudflare rotates certificate authorities, and the bundle covers all of them. ~64 KB flash, no RAM cost.
- **No:** Pinned root certificates. Break silently when Cloudflare changes authority.
- **No:** `setInsecure()`. Encrypted but unauthenticated: a man-in-the-middle could capture the auth token.
- **Yes:** Subsonic token auth (`md5(password + salt)`, fresh salt per request). The password never travels, and MD5 is built into the ESP32 crypto library.
- **No:** Plain-password auth (`p=enc:`). The password is only hex-encoded.
- **Yes:** Artist → Album → Track hierarchy. Matches how the user browses and maps to `getArtists` / `getArtist` / `getAlbum`.
- **Yes:** Load the full artist list at boot, albums and tracks on demand. ~140 albums fit easily, and on-demand loading avoids fetching the whole library.
- **No:** Paged album loading. Needs loading states mid-scroll, which isn't needed at this library size.
- **Yes:** Fixed caps (300 / 50 / 64, 48-char names) in static arrays. Predictable memory on a no-PSRAM chip, per the conventions.
- **Yes:** ArduinoJson filters. Responses are bigger than RAM needs, and only the needed fields are kept.
- **Yes:** The playing album is copied into `Playback` (~9 KB). Browsing never disturbs `n` / `b` / auto-advance.
- **No:** Stop playback when browsing another album. Simpler, but bad to use.
- **Yes:** Albums kept until a different artist is opened; tracks fetched on every open. Back navigation is instant, with no cache logic.
- **Yes:** Accented Latin letters converted to ASCII, other characters shown as `?`. Built-in fonts stay, and readability is good enough.
- **No:** Fonts with wider character coverage. Look and flash cost to evaluate. Own spec.
- **Yes:** Blocking fetches. Each request takes about 1–2 s, and playback catches up through `millis()` deltas. Simpler than async HTTP.
- **Yes:** `FakeLibrary` deleted. Real data replaces it, and a build-flag fallback would be dead code.
- **No:** SD card cache in this spec. The library fits in RAM. The SD card shares the SPI bus with the LCD and needs bus locking. It goes in the SD / offline spec, where the user has allowed free use of the card.
- **No:** Cloudflare Access support. The hostname is unprotected and Navidrome auth is enough.

## Risks

| Risk | Mitigation |
| --- | --- |
| TLS handshake needs ~45 KB heap while a request runs | ~420 KB free after SPEC 01, and the `Library` is ~50 KB static. The acceptance criteria require ≥ 150 KB free after loading. |
| `getArtists` JSON is larger than RAM | Parse straight from the HTTP stream with an ArduinoJson filter. The full body is never held in memory. |
| Embedding the CA bundle in pioarduino is fiddly (build flags, file paths) | Resolved in step 4: the core's precompiled libs already include the full Mozilla bundle, so nothing is embedded. |
| Blocking fetch freezes the UI for 1–2 s (no marquee, no key handling) | "Loading..." is shown first. Keys typed meanwhile stay in the Serial buffer. Playback catches up through `millis()` deltas. |
| Cloudflare may later enable bot protection and block the device | Shows as `BadResponse` (HTTP 403) with the status logged. Would need a Cloudflare rule or Access service token, in its own spec. |
| Navidrome id format changes (longer than 39 chars) | `kIdLen` is 40. An over-long id is logged and the item skipped instead of cut short. |
| Names cut to 48 chars collide or lose meaning | Marquee shows up to 47 chars. Full names arrive with a later spec if needed. |
| Right after the access point drops, WiFi still reads as connected for a few seconds | A fetch then waits out the 10 s timeout and shows "Server unreachable". After that it shows "No WiFi" immediately. Accepted. |
| Clock not set (TLS validity dates) | The ESP32 cert check doesn't require the date by default. If validation fails because of the date, add an SNTP sync before the first request. |

## What is **not** in this spec

- Real audio (I2S DAC, MP3 streaming).
- SD card caching, downloads, offline library.
- Runtime credential entry, NVS storage.
- Physical push buttons.
- Jump-to-letter, search, playlists, favorites, genres.
- Custom fonts with accent support.
- Album art.
- Disc headers.
- Cloudflare Access.
- Scrobbling.

Each one of those, if it lands, goes in its own spec.
