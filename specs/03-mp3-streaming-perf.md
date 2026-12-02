# SPEC 03 — MP3 streaming over I2S with performance metrics

> **Status:** Approved
> **Depends on:** SPEC 02
> **Date:** 2026-12-02
> **Objective:** Replace simulated playback with real HTTPS MP3 streaming (192 kbps transcode) decoded to I2S, and log performance metrics that show whether the ESP32-C6 sustains it alongside the UI.

## Scope

**In:**

- I2S output on GPIO BCK=1, LCK=2, DIN=3 (added to `include/pins.h`). Works with no DAC wired: I2S DMA still runs at the sample rate, so timing and metrics are real.
- Stream URL: Subsonic `stream.view?id=<trackId>&format=mp3&maxBitRate=192` over HTTPS, same token auth and root CA validation as SPEC 02.
- Pipeline: HTTPS source → 32KB RAM buffer (`constexpr`, tunable) → ESP8266Audio MP3 decoder → I2S.
- Simulated playback from SPEC 01/02 replaced by real playback. Same keys and behaviour: `d` plays, `p` toggles pause, `n`/`b` next/prev, auto-advance at track end, stops after the album's last track.
- Pause stops I2S output and keeps the HTTP connection open. If the server drops it while paused, resume restarts the track from 0 and logs the drop.
- Elapsed time comes from samples written to I2S (freezes on underrun). Total still comes from Navidrome's `durationSec`.
- Browsing (Navidrome fetches) stays allowed during playback: two TLS sessions at once, measured, not blocked.
- Stream error mid-track (TLS drop, HTTP error, decode error): playback stops, Now Playing shows an error line, the failure is logged and counted.
- Metrics:
  - decoder underruns (I2S starved)
  - buffer fill %
  - network throughput (kbps)
  - free heap and min free heap
  - time to first audio (key press → first sample out)
  - main-loop max iteration time
- Metric output: one `log_i` line every 5s while playing, a summary line at track end, and serial key `i` to dump stats on demand.
- Two scheduling modes, both measured:
  - (1) baseline: decoder `loop()` called from the Arduino main loop;
  - (2) dedicated FreeRTOS audio task at higher priority than the main loop.

  Results are written into the Results section.
- Pass threshold: 192 kbps over HTTPS, 10 min continuous, 0 underruns with the UI idle, underruns recorded (not required to be 0) while browsing, min free heap ≥ 20KB.

**Out of scope (for future specs):**

- Volume / software gain.
- Seeking, and resume after a dropped connection at the same position (Range / `timeOffset`).
- Other codecs (FLAC, AAC) and raw `format=raw` streams.
- Plain-HTTP streaming.
- SD caching, downloads, offline playback.
- Physical push buttons.
- Gapless playback, prefetching the next track.
- Scrobbling.
- Listening tests and analog audio quality (wait for the DAC, ~2026-12-15).

## Data model

```cpp
// include/pins.h (added)
constexpr int8_t kPinI2sBck = 1;
constexpr int8_t kPinI2sLck = 2;
constexpr int8_t kPinI2sDin = 3;

// include/AudioConfig.h (new)
constexpr size_t kStreamBufferBytes = 32 * 1024;  // ~1.3s at 192 kbps; tune here
constexpr uint16_t kStreamMaxBitRate = 192;       // kbps, sent as maxBitRate
constexpr uint32_t kStatsIntervalMs = 5000;
constexpr bool kAudioTask = false;                // false = baseline (main loop), true = FreeRTOS task

// include/StreamStats.h (new): reset on every track start
struct StreamStats {
  uint32_t startMs;          // millis() at play request
  uint32_t firstAudioMs;     // 0 until first sample written; TTFA = firstAudioMs - startMs
  uint32_t underruns;        // times I2S was starved
  uint32_t bytesIn;          // network bytes received
  uint32_t minFreeHeap;      // lowest ESP.getFreeHeap() seen
  uint32_t maxLoopMs;        // longest main-loop iteration
  uint8_t bufferFillPct;     // last sample
  uint16_t failures;         // stream errors this session (not reset per track)
};

// include/StreamError.h (new)
enum class StreamError : uint8_t { None, Connect, Http, Tls, Decode };

// include/AudioPlayer.h (new): owns source, buffer, decoder, I2S output, stats
class AudioPlayer {
public:
  void begin();                       // I2S init, allocate buffer once
  bool play(const char* trackId, uint16_t durationSec);  // opens stream; false + error on failure
  void stop();
  void setPaused(bool paused);
  void loop();                        // baseline mode: called from main loop; task mode: from task
  bool isRunning() const;             // false after track end or error
  uint32_t positionMs() const;        // from samples written to I2S
  StreamError error() const;
  const StreamStats& stats() const;
  void logStats() const;              // the 5s / `i` / track-end line
};

// include/NavidromeClient.h (added)
// Builds https://<server>/rest/stream.view?<auth>&id=..&format=mp3&maxBitRate=192 into out
bool streamUrl(const char* trackId, char* out, size_t outLen);
```

`Playback` changes:

- `posMs` and `lastTickMs` are removed. Position comes from `AudioPlayer::positionMs()`.
- `playing` stays as play/pause intent.
- `StreamError error` is added, so Now Playing can show the error line.

## Implementation plan

1. Add the I2S pins to `pins.h` and create `AudioConfig.h`. Build passes, nothing else changes.
2. Smoke-test ESP8266Audio on the C6: `AudioPlayer::begin()` inits `AudioOutputI2S` on pins 1/2/3 and plays a tiny MP3 embedded in flash (PROGMEM) at boot. Check: Serial logs decode start/end with no crash, and samples are written at the real rate (a ~2s clip takes ~2s). Confirms ESP8266Audio + the Arduino 3.x I2S driver work on the C6 before networking is involved.
3. Add `NavidromeClient::streamUrl()`. Check: log the URL with the token and salt masked, and confirm by hand (curl from the PC) that it returns `audio/mpeg`.
4. HTTPS source: an `AudioFileSource` over `NetworkClientSecure` with the root CA bundle (ESP8266Audio's `AudioFileSourceHTTPStream` doesn't validate TLS the same way), wrapped in `AudioFileSourceBuffer` (32KB). `AudioPlayer::play()/stop()/loop()` work. A serial debug key plays the first track of the open album. Check: it decodes to the end with no crash.
5. Wire into `Ui`: `d`/`n`/`b`/auto-advance call `AudioPlayer`, `p` calls `setPaused()`, progress uses `positionMs()`. Remove the simulated timing (`posMs`, `lastTickMs`). Check: SPEC 02 keys behave the same with real timing.
6. Stream errors: `StreamError` on `Playback`, playback stops, Now Playing shows an error line, `failures` counter goes up. Check: pull WiFi mid-track (router off or wrong AP) and see the error line and log.
7. Pause-drop handling: on resume, if the connection is dead, log it and restart the track from 0.
8. `StreamStats`: collect all the metrics, log every 5s while playing plus a summary at track end, and add the `i` key. Main-loop max iteration measured in `main.cpp`.
9. Baseline run (`kAudioTask = false`): run the test protocol below and write the numbers into the Results section.
10. Audio task mode: `kAudioTask = true` runs `AudioPlayer::loop()` in a FreeRTOS task at higher priority than the Arduino loop. The UI only reads player state; commands cross over through a small queue or atomic flags. Run the same protocol and record the results.
11. Set the `kAudioTask` default to the winning mode and write the verdict into the Results section.

**Test protocol** (run in steps 9 and 10):

- A. Idle: play ≥10 min continuous (a long track or album playthrough), no keys pressed.
- B. Browsing: while playing, open 5 different artists and 5 albums (`w`/`s`/`d`/`a`).
- C. Pause 60s, then resume.

Record for each: underruns, min free heap, avg kbps, TTFA, max loop ms, and failures.

## Acceptance criteria

- [ ] `pio run` builds with no new warnings in project files.
- [ ] Boot smoke test (step 2) plays the embedded clip on I2S pins 1/2/3 without a crash. Remove the smoke test once streaming works, or keep it behind a flag.
- [ ] `d` on a track starts HTTPS streaming of `stream.view` with `format=mp3&maxBitRate=192` and a validated certificate (no `setInsecure()`).
- [ ] Logged URLs never show the password, token or salt in clear.
- [ ] Elapsed time on Now Playing comes from `positionMs()` and stops advancing while paused.
- [ ] `p` pause/resume, `n`/`b`, auto-advance and stop-after-last-track behave as in SPEC 02.
- [ ] Resume after the connection drops during pause restarts the track from 0 and logs the drop.
- [ ] A stream error mid-track stops playback, shows an error line on Now Playing, logs the error type and increments `failures`.
- [ ] Every 5s while playing, Serial shows one line with underruns, buffer %, kbps, free/min heap and max loop ms.
- [ ] Track end logs a summary line including TTFA.
- [ ] `i` dumps the current stats at any time.
- [ ] Results section has numbers for protocol A/B/C in both baseline and task mode.
- [ ] In the chosen mode, protocol A: 10 min continuous, 0 underruns, min free heap ≥ 20KB.
- [ ] In the chosen mode, protocol B completes without a crash or reboot (underruns recorded, not required to be 0).
- [ ] `kAudioTask` default is set to the chosen mode, with the reason written in Results.

## Decisions

- **Yes:** real playback path with metrics instead of a standalone benchmark. Test results reflect the shipping code, and nothing is thrown away.
- **No:** separate benchmark build env. It would measure a setup that never ships.
- **Yes:** server transcodes to MP3 at 192 kbps. The device has only an MP3 decoder, and a fixed bitrate makes runs comparable.
- **No:** `format=raw`. It can serve FLAC/AAC/320 kbps, which we can't decode or might not sustain.
- **Yes:** HTTPS only, CA validated. It's what ships; the TLS cost is part of what we're measuring.
- **No:** plain-HTTP comparison. Not a configuration we'll use.
- **Yes:** browsing allowed during playback (2 TLS sessions). The real use case; the test should find the heap limit.
- **No:** blocking fetches while playing, or pause-fetch-resume. They hide the problem instead of measuring it.
- **Yes:** pause keeps the connection open; if it dropped, resume restarts from 0. Simple. Exact resume needs Range/`timeOffset` and goes in a later spec.
- **Yes:** stop and show an error on stream failure. Failures stay visible during a perf test.
- **Yes:** `play()` takes `durationSec` (changed during step 6). HTTP/1.0 streams end with the server closing the socket, so a dropped connection looks like a normal end; ending >5s short of the duration counts as `StreamError::Connect`. Keeps all error detection in `AudioPlayer`.
- **No:** `Ui` detecting early ends and reporting them back to the player. Splits error logic across two classes.
- **Yes:** `p` on Now Playing after an error retries the track from 0:00 (added during step 6). Otherwise `p` would auto-advance past the failed track.
- **No:** auto-advance on error. It would hide failures.
- **Yes:** position from samples written to I2S. Accurate, and it freezes on underrun so stalls are visible.
- **No:** `millis()` position. It drifts from the audio and hides stalls.
- **Yes:** measure the baseline (main loop) first, then a FreeRTOS task. The numbers justify the extra complexity, or show it isn't needed.
- **Yes:** 32KB buffer as a `constexpr`. ~1.3s at 192 kbps, affordable without PSRAM, tunable after measuring.
- **Yes:** custom `AudioFileSource` over `NetworkClientSecure`. Reuses SPEC 02's CA bundle validation.
- **No:** ESP32-audioI2S. Recent versions need PSRAM (CLAUDE.md).
- **No:** volume control. Out of scope; analog level is checked when the DAC arrives.
- **Yes:** I2S on GPIO 1/2/3. Exposed on the header, not strapping or USB pins, no conflict with the LCD/SD/LED.

## Risks

- **ESP8266Audio I2S on the C6 with Arduino 3.x.** The library may use the legacy I2S driver or have C6 gaps. Mitigation: step 2 smoke test before any networking. Fallback: our own `AudioOutput` subclass on the IDF 5 `i2s_std` driver.
- **Heap with 2 TLS sessions + a 32KB buffer + MP3 decoder (~30KB) + JSON docs.** It may drop below 20KB or fail allocation during browsing. Mitigation: measure min heap; shrink the buffer or JSON docs; tune mbedTLS buffer size (`CONFIG_MBEDTLS_SSL_IN_CONTENT_LEN`) if needed.
- **Single-core CPU budget.** MP3 decode at 44.1kHz stereo + TLS decrypt + LCD SPI on one RISC-V core at 160MHz. Mitigation: the metrics show the headroom; task priority (step 10).
- **Blocking calls in the main loop** (synchronous Navidrome fetches, full-screen redraws) starve the decoder in baseline mode. Expected; that's what step 10 measures.
- **Server timeout while paused.** Navidrome or a reverse proxy may close the idle connection. Handled by restart-from-0 (step 7).
- **Navidrome transcoding not configured** (ffmpeg missing, or the user's transcoding settings ignore `maxBitRate`). The stream would come back raw. Mitigation: check `Content-Type` and log a warning if it isn't `audio/mpeg`.
- **No DAC until ~2026-12-15.** "Plays fine" is only measured, not heard. Audio artifacts (pops, wrong sample rate) only show up later.

## Results

_Filled in during implementation (steps 9–11)._

| Protocol | Mode | Underruns | Min free heap | Avg kbps | TTFA (ms) | Max loop (ms) | Failures |
|---|---|---|---|---|---|---|---|
| A idle 10 min | baseline | 15 (10:41 played) | 105,188 | 184 | 2235 / 2371 | 1224 | 0 |
| B browsing | baseline | 1944 in 0:50 | 109,748 | 123 | 2774 | 5226 | 0 |
| C pause 60s | baseline | 5 (0:46 played, 0 while paused) | 102,816 | 83 (pause included) | 2472 | 1462 | 0 |
| A idle 10 min | task | 49 (10:38 played) | 93,812 | 184 | 2219 / 2393 | 2710 | 0 |
| B browsing | task | 65 in 11:43 | 46,012 | 184 | 2173 / 2640 / 2252 | 5225 | 0 |
| C pause 60s | task | 1 (0:46 played, 0 while paused) | 96,264 | 84 (pause included) | 2242 | 1032 | 0 |

Baseline notes (2026-12-02, 192 kbps transcode, RSSI -35 to -68 dBm):

- Network is not the bottleneck: 184 kbps sustained, buffer 99% full the whole time.
- CPU is: one `mp3.loop()` call keeps decoding for up to ~1.2 s (5.2 s with fetches) without filling the 65 ms DMA, so libmad on the C6 runs barely faster than real time.
- A: misses the 0-underrun bar (15 in 10:41, ~1.4/min). Heap fine.
- B: each Navidrome fetch blocks the main loop 2-3 s, so audio stops during browsing (1944 underruns in 50 s). No crash, no reboot, all 10 fetches OK.
- C: pause freezes position, no underruns while paused, connection survives 60 s, resume OK.

Task mode notes (audio task priority 2 above the Arduino loop, `vTaskDelay(1)` between `mp3.loop()` calls):

- A: worse than baseline (49 vs 15 underruns). Priority can't add CPU; the extra yields and context switches cost the decoder time it doesn't have.
- B: audio keeps playing while browsing (65 underruns over 11:43 vs 1944 in 50 s), but the UI's Navidrome fetches starve: 7 OK, 15 failed, mostly TLS handshake reset by the server (`-80`) because the handshake runs on leftover CPU. Min heap 46 KB with two TLS sessions (still ≥ 20 KB).
- C: same as baseline, pause/resume fine.
- Main-loop (UI) max stays in seconds in both modes.

**Verdict:** the ESP32-C6 does **not** sustain 192 kbps MP3 over HTTPS with libmad alongside the UI. Neither mode meets the 0-underrun idle threshold (protocol A); both complete protocol B without a crash and keep min free heap ≥ 20 KB.

`kAudioTask` default: **false (baseline)**. It wins the most common case, idle listening (15 vs 49 underruns in ~10:40), and browsing stays reliable (every fetch OK) at the cost of audio stopping during fetches. Task mode keeps audio going while browsing but makes fetches unreliable (15 of 22 failed) and halves free heap.

Next: a follow-up spec to cut decoder CPU (Helix `AudioGeneratorMP3a`, 128 kbps, `-O2`), then re-measure both modes. The task mode code stays behind `kAudioTask` for that comparison.
