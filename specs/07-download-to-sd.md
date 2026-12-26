# SPEC 07 — Download albums to SD

> **Status:** Implemented
> **Depends on:** SPEC 05
> **Date:** 2026-12-25
> **Objective:** Download a whole album from Navidrome to the SD card with one key, so it can be played later from the SD list with WiFi off.

(SPEC 06 is reserved for the round-display UI draft.)

## Scope

**In:**

- New serial key `g` on the track list: downloads the album being browsed to `/music/<album>/`.
- Format: MP3 at up to 192 kbps (`stream.view?format=mp3&maxBitRate=192`), separate from the streaming limit (128).
- Playback stops while downloading, and the UI shows only the Download screen: album, track title, `N / M`, progress bar.
- Tracks already on the card are skipped, so `g` again resumes an interrupted album.
- Each track is written to a `.part` file and renamed to `.mp3` only when it's complete.
- `a` cancels: the current `.part` is deleted, finished tracks stay, and the track list comes back.
- On an error the download stops with a message, and `d` retries (skipping what's done), `a` goes back.
- Free space check before the first track.
- SD list with one level of folders: `/music` shows its album folders first, then loose MP3s. `d` opens a folder, `a` goes back up.
- Measurements, recorded in Results: download speed, min free heap, and one 10 min playback of a downloaded album.

**Out of scope (for future specs):**

- Downloading single tracks, playlists or a whole artist.
- Downloading while music plays, or in the background.
- Deleting files from the device.
- Showing which albums are already downloaded in the Navidrome lists.
- Resuming in the middle of a track (it restarts from its first byte).
- ID3 tags, album art, original-quality (FLAC) files.
- Folders inside folders.
- Task mode (`kAudioTask = true`): `g` logs an error and does nothing, like `o`.

## Data model

```cpp
// include/WaitingTlsClient.h (new; replaces WaitingStream in NavidromeClient.cpp)
// NetworkClientSecure whose readBytes() waits for late data instead of failing.
// HTTPClient::writeToStream() needs it as much as ArduinoJson does.
class WaitingTlsClient : public NetworkClientSecure {
public:
  size_t readBytes(char* buffer, size_t length) override;
};

// include/AudioConfig.h (added)
constexpr uint16_t kDownloadMaxBitRate = 192;  // kbps; SD playback has 0 underruns up to 320 (SPEC 05)

// include/NavidromeClient.h (changed)
bool streamUrl(const char* trackId, uint16_t maxBitRate, char* out, size_t outLen);

// include/DownloadResult.h (new)
enum class DownloadResult : uint8_t { Ok, Skipped, Cancelled, Network, SdWrite };

// include/Downloader.h (new)
class Downloader {
public:
  // Called after every block; false = cancel
  using Progress = bool (*)(void* ctx, uint32_t bytes);
  // Blocks until the track is saved as <dir>/<NN> - <title>.mp3, or fails
  DownloadResult track(const Track& t, uint8_t number, const char* dir, Progress cb, void* ctx);
};

// include/SdLibrary.h (changed)
struct SdLibrary {
  bool mounted = false;
  char folder[kIdLen] = "";  // open folder inside /music, "" = /music itself
  uint8_t folderCount = 0;   // files[0..folderCount) are folders (id = folder name)
  Track files[kMaxTracks];
  uint8_t count = 0;         // folders + files
};
uint8_t sdScan(SdLibrary& lib);  // scans /music/<lib.folder>

// include/Playback.h (added)
char sdFolder[kIdLen] = "";  // folder the SD tracks play from, "" = /music

// include/Screen.h (changed)
enum class Screen : uint8_t { Status, ArtistList, AlbumList, TrackList, NowPlaying, SdList, Download };
```

**Names on the card**

- Folder: the album title. File: `NN - <title>.mp3`, where `NN` is the position in the album (same number as in the track list).
- Both are ASCII already (`toAscii`). The characters FAT32 rejects (`\ / : * ? " < > |`) become `_`, and trailing dots and spaces are removed.
- Both fit `Track::id` (39 chars), so a title keeps its first 30 chars.
- One pure function, `sdSafeName(in, out, size)`, does this. It gets a self-check at boot, like `toAsciiSelfCheck()`.

**When is a track complete?** `HTTPClient::writeToStream()` over HTTP/1.1 returns an error if a chunked body or a `Content-Length` body ends early. A response with neither can't be checked, so it counts as a `Network` failure and the reason is logged.

**Size estimate** for the free space check and the progress bar: `durationSec × 192,000 / 8`. The real file can be smaller (a source below 192 kbps is sent as is), so the bar is capped at 100% and jumps to full at the end.

## Implementation plan

1. **`WaitingTlsClient` + server check.**
   - Move the waiting `readBytes()` from `WaitingStream` into `WaitingTlsClient`, and use it in `NavidromeClient::get()`.
   - Temporary serial key: download the first track of the album to a sink that only counts bytes. Log the HTTP status, `Content-Length`, `Transfer-Encoding`, bytes and kbps, the first time (server transcodes) and the second time (server cache).

   Check: 20 boots with 0 `getArtists` failures (same test as in `docs/known-issues.md`). Both downloads end with a length the code can verify. **If they don't, stop and rethink how completeness is checked before step 2.**
2. **`Downloader::track()`.**
   - `sdSafeName()` with its self-check.
   - Write to `.part`, rename at the end, skip if the `.mp3` exists, delete the `.part` on any failure.
   - The temporary key now saves one real track.

   Check: the file plays on the PC to its end. A second run logs "skipped". Turning the router's WiFi off mid-track leaves no `.mp3` and no `.part`.
3. **SD list with folders.**
   - `sdScan()` reads `lib.folder`, folders first. `d`/`a` move between levels, and playback uses `sdFolder`.

   Check: with a folder and loose files on the card, both levels list and play. `n`/`b`/auto-advance stay inside the folder. `a` in a folder returns to `/music` with that folder selected.
4. **Download screen.**
   - `g` on the track list: stop playback, mount the card, check free space, create the folder, then download each track.
   - Progress is redrawn at most twice per second. `a` is read from serial inside the progress callback.
   - End: "Saved N of M", with `a: back`. Errors: "No SD card", "SD full", "SD write failed", "Connection lost".

   Check: a full album downloads and plays from the SD list with WiFi off. Cancel and retry work.
5. **Measurements.** Fill in Results: speed, heap, and 10 min of playback of a downloaded album.
6. **Cleanup.** Remove the temporary key. Update the README status.

Each step builds and flashes on its own.

## Acceptance criteria

- [x] `pio run` builds with no new warnings in project files.
- [x] `g` on a track list saves every track of the album in `/music/<album>/` as `NN - <title>.mp3`.
- [x] The saved files play from the SD list with WiFi off, in album order, with auto-advance.
- [x] `g` on an album that is already complete downloads nothing and ends with "Saved M of M".
- [x] `g` after a cancel or an error downloads only what's missing.
- [x] Losing WiFi mid-track shows an error, leaves no partial `.mp3` or `.part`, and `d` retries once WiFi is back.
- [x] `a` cancels within 1 s while data is arriving.
- [x] No card, a full card and a card removed mid-download each show their message, and nothing crashes.
- [x] A title with `/`, `:`, `?` or accents gives a valid filename, and the boot log shows "sdSafeName ok".
- [x] `/music` lists folders first, then loose MP3s. The files from SPEC 05 still play.
- [x] Streaming still uses 128 kbps.
- [x] Task mode: `g` logs an error, with no crash.
- [x] Results has the download speed, min free heap (bar: ≥ 20 KB) and underruns in 10 min of playback (bar: 0).

## Decisions

- **Yes:** whole album with one key. It matches how music is browsed here, and it needs no selection UI.
- **Yes:** one folder per album. In a single flat folder every album's track 01 would be listed together, and the 64-file limit would be reached after about five albums. The cost is one extra level in the SD list.
- **No:** `<artist> - <album>` as the folder name. With 39 chars, a long artist name would push out the album title.
- **Yes:** 192 kbps. No underruns from SD in SPEC 05, and about 1.4 MB per minute.
- **No:** 320 kbps. It plays fine too, but takes 1.7x the space and download time.
- **No:** downloading during playback. Two TLS connections, the decoder and SD writes would compete for one core and ~70 KB of heap. SPEC 04 showed what a fetch does to playback.
- **Yes:** `.part` + rename. A power cut or dropped connection never leaves a broken file that looks finished.
- **Yes:** `HTTPClient::writeToStream()` for the transfer. It already handles chunking, lengths and timeouts, so there's no transfer code to write.
- **Yes:** HTTP/1.1 for downloads, although streaming uses HTTP/1.0. With 1.0 and no length, a dropped connection looks the same as the end of the file.
- **Yes:** skip by filename, with no index file. The card's contents are the only state.
- **Yes:** stop at the first error, with no automatic retry. `d` retries, and failures stay visible.

## Risks

| Risk | Mitigation |
|---|---|
| The server or its proxy sends neither `Content-Length` nor chunks | Step 1 checks this before anything is built on it. |
| Slow download (TLS on a 160 MHz core, SD writes, server transcoding) | Step 1 measures it. If an album takes longer than its own playing time, reconsider before step 4. |
| WiFi, TLS and SD writes together run out of heap | Playback is stopped, so the decoder isn't streaming. Log min free heap from step 2. |
| Two albums with the same title share a folder ("Greatest Hits") | Files get mixed but aren't overwritten, unless number and title both match, in which case the track is skipped. Accepted for now. |
| Titles that match in their first 30 chars | The `NN` prefix keeps them apart inside an album. |
| `SD.usedBytes()` can take seconds on a large card | Called once per download, behind "Checking card...". |
| Card removed mid-write corrupts the FAT | Not preventable in software. The write error stops the download with a message. |
| Albums over 64 tracks | Already cut at `kMaxTracks` in the track list. The log says so. |

## What is **not** in this spec

- Single tracks, playlists, artists.
- Background downloads.
- Deleting from the device, or marking downloaded albums.
- Tags, art, FLAC.

Each one of those, if it lands, goes in its own spec.

## Results

### Step 1: server check (2026-12-25)

One track (3:49) downloaded twice to a sink that only counts bytes:

| | First (server transcodes) | Second (server cache) |
|---|---|---|
| Length sent as | `Transfer-Encoding: chunked` | `Content-Length: 5502245` |
| Bytes received | 5,502,245 | 5,502,245 |
| Wait for the response | 1.0 s | 0.9 s |
| Transfer | 9.9 s, 4467 kbps | 10.1 s, 4357 kbps |

- Both forms can be verified by `writeToStream()`, so the plan stands.
- About 20x faster than playing time, SD writes not included.
- Min free heap 98 KB.
- `getArtists` over 20 boots with `WaitingTlsClient`: 0 failures.

### Step 5: measurements (2026-12-26)

| | Result | Bar |
|---|---|---|
| Download speed, with SD writes | ~2.5 Mbps, 13x faster than playing time (5 tracks, 2478-2533 kbps) | - |
| Min free heap while downloading | 64 KB | >= 20 KB |
| Playback of a downloaded album, WiFi off, 10:20 | 0 underruns, CPU 53-54%, min heap 158 KB | 0 underruns |

- The playback covered one whole track (5:46), auto-advance, and 4:34 of the next one.
- Writing to the card cuts the speed from ~4.4 to ~2.5 Mbps. A 45 min album takes about 3.5 min.
- 20 folder changes during playback caused 2 underruns (18 before the scan stopped opening every
  file and the audio was refilled before the redraw).
- WiFi loss (router off) and card removal were checked by hand. The full card was only simulated, by
  faking 0 bytes free.
