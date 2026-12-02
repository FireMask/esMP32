# SPEC 01 — Browse and Now Playing UI with fake library

> **Status:** Implemented
> **Depends on:** none
> **Date:** 2026-12-01
> **Objective:** A portrait LovyanGFX UI on the ST7789 that browses a hardcoded album → track library and shows a Now Playing screen with simulated playback, driven by Serial keystrokes.

## Scope

**In:**

- Move the display class from `src/main.cpp` to `include/Display.h` (renamed `Display`), with pins in `include/pins.h`.
- Hardcoded library in `include/FakeLibrary.h` / `src/FakeLibrary.cpp`: 10 albums (more than the 7 visible rows, so the album list scrolls), 3–8 tracks each, with title, artist and duration.
- Album list screen: scrollable list with the selected row highlighted in teal.
- Track list screen: the tracks of the selected album, scrollable, selected row highlighted.
- Now Playing screen: title, artist, album, track N/M, progress bar, elapsed/total time, play/pause icon.
- Simulated playback: progress advances in real time with `millis()` while playing, freezes when paused, and auto-advances to the next track at the end. Playback stops after the album's last track.
- Marquee scroll for the selected row's title and the Now Playing title when wider than the screen. Other overflowing text is truncated with "..." (built-in fonts are ASCII only, no "…" glyph).
- Partial redraws: only changed regions repaint, using small strip sprites (progress bar, marquee line). No full-screen sprite.
- Serial key input, one char at a time, no Enter needed:
  - `w` / `s`: move selection up/down in lists.
  - `d`: select (album → track list; track → start playback and open Now Playing).
  - `a`: back (track list → album list; Now Playing → that album's track list). Playback continues.
  - `p`: on browse screens, jump to Now Playing (ignored if nothing is loaded). On Now Playing, toggle play/pause.
  - `n` / `b`: next/previous track, on any screen while a track is loaded.
- Dark theme: black background, white text, teal accent. LovyanGFX built-in fonts only.
- Portrait orientation, 172x320.

**Out of scope (for future specs):**

- Physical push buttons (GPIO wiring, debounce).
- Navidrome / Subsonic API, WiFi.
- Real audio playback (I2S DAC, MP3 decode).
- SD card downloads and offline library.
- Album art.
- Status bar (WiFi, battery, clock).
- Artist and playlist browsing, root menu.
- Settings screen.
- Landscape orientation.
- LVGL.

## Data model

```cpp
// include/Track.h, include/Album.h — stored in flash, no heap allocation
struct Track {
  const char* title;
  uint16_t durationSec;
};

struct Album {
  const char* title;
  const char* artist;
  const Track* tracks;
  uint8_t trackCount;
};

// include/FakeLibrary.h (data in src/FakeLibrary.cpp)
extern const Album kLibrary[];
extern const uint8_t kLibraryCount;  // 10

// include/Screen.h, include/UiState.h, include/Playback.h — runtime UI state
enum class Screen : uint8_t { AlbumList, TrackList, NowPlaying };

struct UiState {
  Screen screen = Screen::AlbumList;
  uint8_t albumSel = 0;    // highlighted row in album list
  uint8_t trackSel = 0;    // highlighted row in track list
  uint8_t listTop = 0;     // first visible row (scroll offset), shared by both lists
};

struct Playback {
  int8_t album = -1;       // -1 = nothing loaded
  uint8_t track = 0;
  bool playing = false;
  uint32_t posMs = 0;      // elapsed position, frozen while paused
  uint32_t lastTickMs = 0; // millis() at the last update, used to advance posMs
};
```

Conventions:

- Track duration is in seconds and shown as `m:ss`.
- Screen coordinates: origin top-left, 172 wide × 320 tall.
- Library text is ASCII only, because the built-in fonts have no accents.
- Track artist = album artist (no per-track artists in this spec).
- Code follows `docs/conventions.md`: headers in `include/`, one type per header, PascalCase file names, `k`-prefixed constants.

## Implementation plan

1. Move the display class from `src/main.cpp` to `include/Display.h` (class `Display`, pins in `include/pins.h`). `main.cpp` includes it and still fills the screen red. Manual test: flash, the screen shows red.
2. Create `include/Track.h`, `include/Album.h` and `include/FakeLibrary.h` / `src/FakeLibrary.cpp` with the structs and 10 albums of 3–8 ASCII tracks. Make at least one title longer than the screen width and at least one track very short (~0:10) for testing auto-advance. `setup()` prints the library over Serial. Manual test: `pio device monitor` shows every album and track.
3. Create `include/Ui.h` / `src/Ui.cpp` (class `Ui`) with `UiState`, the dark theme colors (`include/Theme.h`), and the album list screen (rows, teal highlight, truncation with "..."). Manual test: flash, the album list is visible.
4. Add serial key reading in `main.cpp` and wire `w` / `s` to album list selection with scrolling (`listTop`). Manual test: `w` / `s` move the highlight, and the list scrolls past the visible rows.
5. Add the track list screen. `d` on an album opens it and `a` returns to the album list. Manual test: navigate into every album and back.
6. Add `Playback` and the static Now Playing layout (title, artist, album, track N/M, progress bar, times, play/pause icon). `d` on a track loads it and opens Now Playing. `a` returns to the track list. `p` on browse screens jumps to Now Playing. Manual test: select a track, the fields match the library.
7. Simulated playback: `posMs` advances with `millis()` while playing. `p` toggles play/pause on Now Playing. The progress bar and elapsed time repaint once per second through a strip sprite. Manual test: time advances, pause freezes it.
8. Track changes: `n` / `b` skip tracks on any screen, and a track that ends auto-advances to the next one. Playback stops after the album's last track. Manual test: let the short track end, use `n` / `b`.
9. Marquee scroll for the selected row's title and the Now Playing title when they are wider than 172px, drawn through a strip sprite. Manual test: the long title scrolls smoothly, and short titles stay still.

Each step builds and flashes on its own.

## Acceptance criteria

- [x] `pio run` builds with no errors.
- [x] After boot, the screen shows the album list with the first album highlighted in teal on a black background.
- [x] `w` / `s` move the highlight one row, and the list scrolls when the highlight passes the last visible row.
- [x] `w` on the first row and `s` on the last row do nothing (no wrap-around).
- [x] `d` on an album shows its tracks, and `a` returns to the album list with the same album still highlighted.
- [x] `d` on a track opens Now Playing, which shows the correct title, artist, album, track N/M and total time.
- [x] Elapsed time increases by 1 second every second while playing, and the progress bar grows to match.
- [x] `p` on Now Playing freezes the elapsed time and shows the paused icon. Pressing `p` again resumes from the same position.
- [x] `a` on Now Playing returns to the track list, and pressing `p` there returns to Now Playing with the elapsed time still advancing.
- [x] `p` on a browse screen does nothing before any track has been loaded.
- [x] `n` / `b` change to the next/previous track, and the Now Playing fields update.
- [x] A track that reaches its end auto-advances to the next track. After the last track of the album, playback stops in the paused state.
- [x] A title wider than 172px scrolls horizontally on the selected row and on Now Playing. A title that fits does not move.
- [x] Non-selected overflowing titles end in "...".
- [x] No visible full-screen flicker during progress updates or marquee scrolling.
- [x] Free heap reported over Serial after boot is at least 150 KB (no full-screen sprite).

## Decisions

- **Yes:** LovyanGFX direct drawing. Already a dependency and verified on this panel, with a small RAM footprint.
- **No:** LVGL. Large RAM and flash cost on a no-PSRAM chip that later has to fit the MP3 decoder and HTTP streaming.
- **Yes:** Partial redraws with small strip sprites. Flicker-free where it matters.
- **No:** Full-screen sprite (110 KB). About half the free heap.
- **Yes:** Portrait 172x320. Long vertical lists suit a music browser.
- **No:** Landscape. More horizontal room for titles, but fewer list rows. Could be revisited in its own spec.
- **Yes:** Hardcoded fake library in flash. Lets the UI be built before WiFi, Navidrome and the DAC exist (DAC arrives ~2026-12-15).
- **Yes:** Albums → tracks hierarchy. Shallowest useful browse, and it maps to Navidrome's `getAlbumList2` / `getAlbum`.
- **No:** Artists, playlists, root menu. Deferred to the Navidrome spec.
- **Yes:** Serial keystrokes as input. Buttons aren't wired yet, and the key set maps 1:1 to future buttons.
- **Yes:** `p` is context-dependent: jump to Now Playing on browse screens, play/pause on Now Playing. Avoids an extra key.
- **Yes:** Marquee for the selected row and the Now Playing title only. Long titles are common at 172px. Scrolling every row would be noisy and costly.
- **No:** Album art. JPEG decode plus a cover buffer costs RAM. Own spec if it lands.
- **No:** Status bar. Without WiFi or a battery, its indicators would be fake clutter.
- **Yes:** Dark theme with a teal accent and built-in fonts. No font files to manage.
- **Yes:** Playback stops after the album's last track. No repeat or shuffle in this spec.

## Risks

| Risk | Mitigation |
| --- | --- |
| Marquee strip sprite redraws too slowly over shared SPI at 40 MHz | Sprite is only 172 × one text line (~6 KB). If it stutters, lower the scroll rate or the step size. |
| Serial input blocks or drops chars | Read with `Serial.available()` in `loop()`, never `readString()`. |
| `millis()` overflow after ~49 days | Use unsigned subtraction (`now - lastTickMs`), which is overflow-safe. |
| LCD and SD share the SPI bus (`bus_shared = true`) | No SD access in this spec. The SD spec must handle bus locking. |
| Built-in fonts lack accented chars, and real Navidrome titles will have them | Fake library stays ASCII. The Navidrome spec decides on transliteration or a custom font. |

## What is **not** in this spec

- Physical push buttons.
- Navidrome / WiFi.
- Real audio (I2S DAC, MP3 decode).
- SD card downloads / offline library.
- Album art.
- Status bar.
- Artist / playlist browsing, root menu.
- Settings screen.
- Landscape orientation.
- LVGL.

Each one of those, if it lands, goes in its own spec.
