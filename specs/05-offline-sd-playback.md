# SPEC 05 — Offline SD playback

> **Status:** Implemented
> **Depends on:** SPEC 04
> **Date:** 2026-12-04
> **Objective:** Play MP3 files copied to the SD card's `/music` folder with WiFi off, and measure whether the ESP32-C6 decodes 128/192/320 kbps without underruns when no TLS or network is involved.

## Scope

**In:**

- Mount the SD card (FAT32, CS=4) on the SPI bus shared with the LCD (`bus_shared = true` stays).
- New serial key `o`: opens an "SD" list screen with the `*.mp3` files in `/music` (root level only), sorted by name, up to `kMaxTracks` (64).
- WiFi off (`WiFi.mode(WIFI_OFF)`) while the SD screen is open or an SD file plays. `a` from the SD list turns WiFi back on and shows the artist list from RAM (no refetch). If WiFi doesn't come back, the existing WiFi error path applies.
- SD list uses the track-list look and keys: `w`/`s` move, `d` plays, `a` back.
- Now Playing for an SD file: filename without `.mp3` as the title, elapsed time from samples, total shown as `--:--`. `p`/`n`/`b` work as for albums. Auto-advance to the next file, stop after the last one.
- Status lines: "No SD card" (mount failed), "No MP3 in /music" (empty folder).
- Same stats lines as SPEC 04 (underruns, buffer %, kbps = SD read rate, heap, loop max, TTFA, decode avg/max µs, decode CPU %).
- Measurements, recorded in Results (baseline mode, Helix, `-O2`):
  - A-SD: 10 min idle playback for each test file (128 / 192 / 320 kbps CBR, same track).
  - B-SD: browsing the SD list while playing 192.
  - One-off: A-SD at 192 with libmad (`AudioGeneratorMP3`) swapped in temporarily, then reverted. No switch is left in the code.
- Pass bar: 0 underruns in A-SD at 192, B-SD without a crash (underruns recorded), min free heap ≥ 20 KB. 128 and 320 are for information.

**Out of scope (for future specs):**

- Downloading tracks from Navidrome to SD (the CLAUDE.md offline requirement): next spec if this one passes.
- ID3 tags, album art, duration from headers or VBR scanning.
- Subfolders, sorting options, more than 64 files.
- SD playback in task mode (`kAudioTask = true`): `playFile()` logs an error and refuses.
- Mixing SD and Navidrome tracks in one queue.
- exFAT cards (FAT32 only, as `docs/board.md` says).
- The `isRunning()` race fix (separate small change).

## Data model

```cpp
// include/pins.h (added)
constexpr int8_t kPinSdCs = 4;  // shares SCLK/MOSI/MISO 7/6/5 with the LCD

// include/SdLibrary.h (new): static, separate from the Navidrome Library so browsing state survives
struct SdLibrary {
  bool mounted = false;
  Track files[kMaxTracks];  // id = filename in /music (≤ 39 chars, longer names skipped + logged)
                            // title = filename without ".mp3", ASCII, cut to kNameLen
                            // artist = "" ; durationSec = 0 (shown as --:--)
  uint8_t count = 0;
};
bool sdMount();                 // SD.begin on the shared bus; false = "No SD card"
uint8_t sdScan(SdLibrary& lib); // fills files from /music, sorted by name; returns count

// include/Screen.h (changed)
enum class Screen : uint8_t { Status, ArtistList, AlbumList, TrackList, NowPlaying, SdList };

// include/UiState.h (added)
uint8_t sdSel = 0;  // highlighted row in the SD list

// include/Playback.h (added)
bool fromSd = false;  // true = tracks[].id is a filename in /music; play via playFile()

// include/AudioPlayer.h (added)
bool playFile(const char* path);  // "/music/<id>"; baseline only (task mode logs + returns false)
// owns an AudioFileSourceSD next to HttpsStreamSource; same 32 KB buffer, decoder, I2S, stats
```

- `Track` is reused as is, so Now Playing and the list drawing need no new types.
- `SdLibrary` costs about 8.5 KB of static RAM (64 × `Track`).

## Implementation plan

1. SD mount smoke test: add `kPinSdCs`, create `SdLibrary.h/.cpp` with `sdMount()`, and call it once at boot after `lcd.init()`. Log mount OK/fail and the card size. Check: the log shows the card, and the LCD still draws correctly afterwards (shared bus).
2. `sdScan()`: list `/music/*.mp3`, skip names over 39 chars (logged), sort by name, fill `SdLibrary`. Check: boot log prints the count and the first 3 names.
3. SD list screen: `Screen::SdList`, `UiState::sdSel`, key `o` opens it (mounts and scans on open, not at boot: remove the step 1–2 boot calls), `w`/`s` move, `a` back. Status lines for no card / empty folder. WiFi off on open and back on with `a`. Check: the list shows the test files, and `a` returns to the artists with WiFi reconnected.
4. `AudioPlayer::playFile()`: `AudioFileSourceSD` → the same 32 KB buffer → Helix → I2S, with the same stats. Task mode logs an error and returns false. Check: a serial debug key plays the first file to its end.
5. Wire it into the UI: `d` on the SD list loads `Playback` (`fromSd = true`, copy of the files) and plays. `p`/`n`/`b`/auto-advance route to `playFile()` when `fromSd`. Now Playing shows `--:--` for the total. Check: next/prev/pause and auto-advance work across 2 files.
6. Measurement A-SD at 128 / 192 / 320 and B-SD at 192 (baseline, Helix, `-O2`), recorded in Results.
7. One-off libmad: swap to `AudioGeneratorMP3`, run A-SD at 192, record, revert to Helix. Check: the code matches step 5 again (`git diff` clean in `AudioPlayer`).
8. Write the verdict in Results: pass/fail against the bar, decode CPU without TLS vs SPEC 04 with TLS, and Helix vs libmad offline.

**Test files** (copied by the user to `/music`): one track ≥ 10 min (or several files at the same bitrate adding up to ≥ 10 min) as CBR MP3 at 128, 192 and 320 kbps, 44.1 kHz stereo. Plus 2 short files for the step 5 next/prev check.

**Test protocol:**

- A-SD: play ≥ 10 min of one bitrate, no keys pressed.
- B-SD: while playing 192, 40 × `w`/`s` on the SD list (each press redraws the list over the shared SPI bus).

Record: underruns, min free heap, TTFA, max loop ms, decode avg/max µs, decode CPU %, failures.

## Acceptance criteria

- [x] `pio run` builds with no new warnings in project files.
- [x] Boot shows no SD access. `o` mounts the card, and the log shows the card size and the file count.
- [x] `o` with no card shows "No SD card", with an empty `/music` shows "No MP3 in /music", and `a` goes back in both cases.
- [x] SD list shows the `/music/*.mp3` files sorted by name, `w`/`s` move, and names over 39 chars are skipped and logged.
- [x] While the SD screen is open or an SD file plays, `WiFi.status()` is not connected (WiFi off). `a` from the SD list reconnects WiFi and shows the artist list without a Navidrome fetch.
- [x] `d` plays the selected file. Now Playing shows the filename as the title, elapsed time, and `--:--` total.
- [x] `p` pauses and resumes, `n`/`b` change file, and auto-advance plays the next file and stops after the last.
- [x] LCD drawing stays correct while an SD file plays (no corrupted rows from the shared bus).
- [x] In task mode, `playFile()` logs an error and returns false (no crash).
- [x] Results has A-SD numbers for 128, 192 and 320, and B-SD numbers at 192.
- [x] Results has the libmad A-SD 192 one-off, and `AudioPlayer` uses Helix again afterwards.
- [x] Verdict in Results: pass/fail against the bar (0 underruns in A-SD 192, B-SD without crash, min free heap ≥ 20 KB), plus decode CPU offline vs SPEC 04.

## Decisions

- **Yes:** files copied from the PC to `/music`. Measures decode without TLS cheaply, with no download code.
- **No:** device downloads from Navidrome in this spec. A bigger feature: the next spec, if this one passes.
- **Yes:** WiFi off during SD playback. That's the real offline and battery case, and it frees the CPU the radio uses.
- **No:** WiFi connected but idle. A hybrid case nobody ships.
- **Yes:** flat SD list screen on key `o`, reusing the track-list look. The minimum UI to pick a file, without a new widget.
- **No:** serial-only playback. It can't test the shared SPI bus with real redraws.
- **Yes:** reuse `Track` for SD files (`id` = filename). Now Playing and the list drawing need no new types.
- **Yes:** separate static `SdLibrary` (~8.5 KB). Browsing state for Navidrome survives a trip to the SD screen.
- **No:** reusing `Library` arrays. They'd clobber the artist/album lists.
- **Yes:** filename as title, `--:--` total. No tag parsing, and the position stays sample-exact.
- **No:** duration from file size ÷ bitrate. Wrong for VBR files.
- **Yes:** mount and scan on `o`, not at boot. Boot doesn't touch the card, and a removed card is detected when it's needed.
- **Yes:** `o` during a Navidrome track stops and unloads it. The stream can't survive WiFi off, and a clean stop beats a connection error.
- **Yes:** `d` on "No SD card" / "No MP3 in /music" mounts and scans again, so a card can be inserted without leaving the screen.
- **Yes:** skip the ID3v2 tag before decoding. Embedded cover art can contain bytes that look like MP3 frames. Reading tags stays out of scope.
- **Yes:** same test track at 128 / 192 / 320. Maps directly onto the SPEC 04 numbers.
- **Yes:** one-off libmad measurement, reverted afterwards. Answers whether SPEC 04 picked the right decoder, without a switch left in the code.
- **Yes:** baseline mode only for SD. It's the default, and task mode's problems were network fetches, which don't happen offline.
- **Yes:** pass bar = 0 underruns at 192, with 128 and 320 for information. 192 is the project's target bitrate.

## Risks

| Risk | Mitigation |
|---|---|
| Arduino `SD` (SPIClass) and LovyanGFX (ESP-IDF `spi_bus`) fight over SPI2 | Step 1 checks mount + LCD drawing together. If they conflict, give SD the LovyanGFX-initialized bus (`SD.begin(cs, SPI, freq)` after `SPI.begin(7, 5, 6)`), or lower the SD clock. |
| LCD redraws block SD reads mid-track (shared bus), causing underruns | B-SD measures exactly that. The 32 KB buffer covers short redraws. |
| SD read speed too low or jittery at 320 kbps | 320 is information only. Buffer % in the stats shows whether reads keep up. |
| WiFi off/on cycling leaves WiFi broken | Step 3 check. The existing reconnect path and error status line handle a failed reconnect. |
| Card is exFAT (SDXC > 32 GB) | Mount fails and shows "No SD card". Reformat to FAT32, as `docs/board.md` says. |
| Long filenames (> 39 chars) | Skipped and logged. The user renames them. |

## What is **not** in this spec

- Downloading from Navidrome to SD.
- Tags, album art, real durations, subfolders.
- Task-mode SD playback, mixed SD/Navidrome queues.
- The `isRunning()` race fix.

Each one of those, if it lands, goes in its own spec.

## Results

_Filled in during implementation (steps 6–8)._

**Step 6 — A-SD and B-SD** (2026-12-25, Waveshare board, baseline, Helix, `-O2`, WiFi off, commit `eb42b2e`, driven over serial by script). Test files: one 5:05 FLAC looped to 10:30 and encoded with LAME as CBR, 44.1 kHz stereo.

| Protocol | Kbps | Underruns | Min free heap | Read kbps | TTFA (ms) | Max loop (ms) | Dec avg/max (µs) | Decode CPU % | Failures |
|---|---|---|---|---|---|---|---|---|---|
| A-SD 10:30 | 128 | 0 | 157,544 | 127 | 111 | 31 | 22 / 47,641 | 53 | 0 |
| A-SD 10:30 | 192 | 0 | 157,636 | 191 | 112 | 31 | 23 / 47,531 | 54 | 0 |
| A-SD 10:30 | 320 | 0 | 157,636 | 319 | 111 | 31 | 25 / 47,491 | 56 | 0 |
| B-SD, 40 moves | 192 | 0 | 157,572 | 202 | 112 | 53 | 24 / 47,601 | 53 | 0 |

- The three A-SD files played back to back through auto-advance. B-SD numbers are from 0:24 of playback, right after the 40 key presses.
- The pass bar is met: 0 underruns in A-SD at 192, B-SD without a crash (and 0 underruns), min free heap ≥ 20 KB.
- Bitrate barely matters: 128 → 320 costs 3 points of decode CPU.
- Found on the way: switching tracks mid-song caused 1–2 underruns, because Helix kept the previous track's samples. Fixed in `eb42b2e` (10 of 10 switches with 0).
- **SPEC 04 can't be used as the "with TLS" reference as is.** It recorded 94% decode CPU and 41 underruns per 10 min at 128 kbps. Short Navidrome streams on 2026-12-25 (about 30 s, 128 kbps, same settings) showed 58–60% and 0 underruns. The cause is unknown. Protocol A was rerun the same day (see SPEC 04 Results): 58–59% and no decoder underruns.

**Step 7 — libmad one-off** (2026-12-25, same file, protocol and flags as step 6; `AudioGeneratorMP3` swapped in, then reverted and the Helix build flashed again):

| Decoder | Protocol | Underruns | Min free heap | Read kbps | TTFA (ms) | Max loop (ms) | Dec avg/max (µs) | Decode CPU % | Failures |
|---|---|---|---|---|---|---|---|---|---|
| libmad | A-SD 10:30, 192 | 1 | 158,404 | 191 | 64 | 37 | 22 / 59,450 | 53 | 0 |
| Helix (step 6) | A-SD 10:30, 192 | 0 | 157,636 | 191 | 112 | 31 | 23 / 47,531 | 54 | 0 |

- The libmad underrun came in the first 5 s, and none followed in the other 10 min. The script skipped through three tracks right before, and the one-off didn't have the `eb42b2e` fix for leftover samples, so it probably comes from the switch and not from decoding speed. Not confirmed with a clean start.
- Free heap at boot: 196 KB with libmad, 166 KB with Helix. While playing they are equal (~158 KB).

**Verdict: pass.** 0 underruns in A-SD at 192 (and at 128 and 320), B-SD without a crash, min free heap 157 KB (bar: 20 KB).

- The C6 has room to spare for offline playback: decode CPU 53–56%, whatever the bitrate.
- Helix and libmad cost the same offline (54% vs 53%), so Helix stays. SPEC 04's gap between them doesn't show up here.
- Offline vs TLS: SPEC 04 recorded 97% at 192 and 94% at 128, against 54% and 53% offline. The rerun on 2026-12-25 gives 59% at 192 and 58% at 128, so streaming over TLS costs about 5 points more than SD.
- All acceptance criteria pass. The on-screen ones (SD list, Now Playing, drawing during playback, no-card and empty-folder messages) were checked by hand on the device.
