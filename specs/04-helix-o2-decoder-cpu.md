# SPEC 04 — Decoder CPU: Helix + -O2

> **Status:** Implemented
> **Depends on:** SPEC 03
> **Date:** 2026-12-02
> **Objective:** Cut MP3 decode CPU on the ESP32-C6 by switching to the Helix decoder, then `-O2`, then 128 kbps only if still short, re-measuring after each change against the SPEC 03 pass bar.

## Scope

**In:**

- Replace `AudioGeneratorMP3` (libmad) with `AudioGeneratorMP3a` (Helix) in `AudioPlayer`. Same ESP8266Audio library, no new dependency.
- Build with `-O2` for the whole project: `build_unflags = -Os`, `build_flags += -O2` in `platformio.ini`.
- Drop to 128 kbps (`kStreamMaxBitRate = 128`) only if Helix + `-O2` still misses the pass bar.
- New metric: decode time per `mp3.loop()` call (avg and max µs), reset per track, shown in the 5s line, the `i` dump and the track-end summary.
- Log the CPU frequency once at boot (expect 160 MHz).
- Measurement steps, each recorded in Results:
  1. Helix @ 192 kbps, `-Os`.
  2. Helix @ 192 kbps, `-O2`.
  3. Helix @ 128 kbps, `-O2` (only if step 2 fails).
- Protocol per measurement step: A (idle 10 min) and B (browsing) in both modes (`kAudioTask` false/true). C (pause/resume) only in the winning mode of the final step.
- Pass bar unchanged from SPEC 03: 0 underruns in A, B completes without a crash, min free heap ≥ 20 KB.
- Final verdict in Results: the winning config and `kAudioTask` default. If nothing passes, record "C6 insufficient, consider ESP32-S3". No hardware change in this spec.

**Out of scope (for future specs):**

- Keeping libmad selectable (git history has it, and SPEC 03 numbers are its baseline).
- Per-file / library-only optimization flags.
- CPU overclock or other chip settings.
- Hardware change (ESP32-S3 or classic ESP32): separate decision.
- Buffer size tuning, other codecs, volume, gapless (same as SPEC 03).

## Data model

```cpp
// include/StreamStats.h (added fields, reset per track like the rest)
uint64_t decodeUsTotal = 0;  // sum of time spent inside mp3.loop()
uint32_t decodeCalls = 0;    // mp3.loop() calls; avg = decodeUsTotal / decodeCalls
uint32_t decodeMaxUs = 0;    // longest single mp3.loop() call

// include/AudioPlayer.h (changed)
AudioGeneratorMP3a mp3;      // was AudioGeneratorMP3 (libmad)

// include/AudioConfig.h (unchanged unless measurement step 3 runs)
constexpr uint16_t kStreamMaxBitRate = 192;  // 128 only if Helix + -O2 fails
```

```ini
; platformio.ini (added)
build_unflags = -Os
build_flags = ... -O2
```

- Decode time is measured with `micros()` around each `mp3.loop()` call.
- The 5s line adds `dec avg/max us`. Decode CPU % = `decodeUsTotal` / elapsed play time, logged at track end.

## Implementation plan

1. Decode-time metric: add the `StreamStats` fields, wrap `mp3.loop()` with `micros()`, and add `dec avg/max us` to the 5s line, the `i` dump and the track-end summary (plus decode CPU %). Log the CPU frequency at boot. Still on libmad. Check: one short track shows the new fields, and the boot log shows 160 MHz.
2. Libmad reference point: play 2 min in baseline mode and record decode avg/max µs and CPU % in Results. This puts the new metric next to the SPEC 03 numbers.
3. Switch to Helix: `AudioGeneratorMP3` → `AudioGeneratorMP3a`. Check: the boot smoke clip and one streamed track decode to the end with no crash, and the min free heap is logged (Helix allocates differently).
4. Measurement step 1 (Helix, 192, `-Os`): protocol A and B in both modes, recorded in Results.
5. Add `-O2` (`build_unflags = -Os`, `-O2` in `build_flags`). Check: builds, flash size noted in Results.
6. Measurement step 2 (Helix, 192, `-O2`): protocol A and B in both modes, recorded.
7. Only if step 6 misses the pass bar: `kStreamMaxBitRate = 128`, then measurement step 3, A and B in both modes, recorded. Otherwise mark it skipped in Results.
8. Protocol C in the winning mode of the final config. Set the `kAudioTask` default and the final `kStreamMaxBitRate`, and write the verdict in Results ("C6 insufficient, consider ESP32-S3" if nothing passed).

**Test protocol:** same A/B/C as SPEC 03. Record for each: underruns, min free heap, avg kbps, TTFA, max loop ms, decode avg/max µs, decode CPU %, failures.

## Acceptance criteria

- [x] `pio run` builds with no new warnings in project files, with `-O2` active (`-Os` absent from the compile line).
- [x] Boot log shows the CPU frequency.
- [x] 5s line, `i` dump and track-end summary show decode avg/max µs, and the track-end summary shows decode CPU %.
- [x] `AudioPlayer` uses `AudioGeneratorMP3a`, and `AudioGeneratorMP3` is no longer referenced in `src/` or `include/`.
- [x] Results has a libmad decode-time reference (step 2).
- [x] Results has A and B numbers in both modes for measurement steps 1 and 2, and for step 3 or a "skipped, step 2 passed" note.
- [x] Results has C numbers for the final config in the winning mode.
- [x] `kAudioTask` and `kStreamMaxBitRate` defaults match the final config, with the reason in Results.
- [x] Verdict in Results states pass/fail against the SPEC 03 bar (0 underruns in A, B without crash, min free heap ≥ 20 KB). If fail, it says "C6 insufficient, consider ESP32-S3".

## Decisions

- **Yes:** one change at a time (Helix → `-O2` → 128 kbps). Shows which change actually helped.
- **No:** all changes at once. A pass or fail wouldn't say which one mattered.
- **Yes:** replace libmad with Helix. SPEC 03 numbers are the libmad baseline, and git keeps the old code.
- **No:** `constexpr` decoder switch. Dead flexibility once the comparison is done.
- **Yes:** `-O2` for the whole build. One line in `platformio.ini`, and 8MB of flash covers the size cost.
- **No:** `-O2` only for the decoder files. Needs an extra build script for an unproven gain.
- **Yes:** 128 kbps only as the last change. 192 is the target, and decode cost barely drops with bitrate, so it mainly saves TLS and network work.
- **Yes:** decode-time metric (avg/max µs, CPU %). Underruns only say pass/fail. Decode time shows how much headroom is left.
- **Yes:** re-measure A and B in both modes, C only in the final winner. Mode ranking may flip with a cheaper decoder. Pause/resume doesn't depend on the decoder.
- **Yes:** pass bar unchanged from SPEC 03. Results stay comparable.
- **No:** CPU overclock. The C6 maxes out at 160 MHz.
- **No:** hardware change in this spec. If it fails, the verdict recommends the ESP32-S3, and that's a separate decision.

## Risks

| Risk | Mitigation |
|---|---|
| Helix needs more heap or stack than libmad, so the min free heap drops or the task stack overflows | Step 3 logs min free heap. Raise the audio task stack in `AudioConfig.h` if task mode crashes. |
| Helix has quirks on RISC-V (it was tuned for ARM, here it runs the generic C path) | Step 3 smoke clip and a full streamed track before measuring. If it fails, record it and continue with libmad + `-O2`. |
| `-O2` exposes undefined behaviour or breaks something that worked at `-Os` | Run the smoke clip and the SPEC 02 browse keys after step 5. Revert the flag if anything regresses, and record that. |
| `micros()` around `mp3.loop()` adds its own cost | Negligible (~1 µs per call against ms-scale decode), so accepted. |
| Results vary between runs (WiFi, server load) | Same track and album for every step. Record RSSI as in SPEC 03. |

## What is **not** in this spec

- ESP32-S3 / hardware change.
- Selectable decoder, per-file flags, overclock.
- Buffer tuning, codecs, volume, gapless.

Each one of those, if it lands, goes in its own spec.

## Results

_Filled in during implementation (steps 2, 4, 6–8)._

Boot: CPU 160 MHz, free heap 205 KB.

**Step 2 — libmad reference** (2026-12-02, baseline mode, `-Os`, 192 kbps, RSSI -35 dBm, first artist / first album / first track, 2:00 played):

| Decoder | Flags | Kbps | Dec avg (µs) | Dec max (µs) | Decode CPU % | Underruns (2:00) | Min free heap | TTFA (ms) |
|---|---|---|---|---|---|---|---|---|
| libmad | `-Os` | 185 | 998 | 1,760,626 | 98 | 5 | 105,184 | 2223 |

- Decode CPU % sits at 98%, so libmad uses almost all of real time. That's consistent with SPEC 03 (~1.4 underruns/min there, 2.5/min here).
- `mp3.loop()` also pulls from the HTTPS source, so the decode time includes TLS decrypt and the buffer copies, not only libmad.
- The 1.76 s max is the first call (stream sync and initial decode, the CPU % reads 102% at 0:02). It stays fixed afterwards.

**Step 3 — Helix switch check** (2026-12-03, baseline, `-Os`, RSSI -60 dBm):

- Smoke clip OK (2045 ms). Track 1 (4:52) decoded to the end, and auto-advance to track 2 worked. No crash.
- Free heap at boot 175 KB vs 205 KB with libmad: Helix holds ~30 KB permanently (it allocates in its constructor). Min free heap while streaming 103.7 KB.
- First pass: 92 underruns in 4:52 (19/min), decode CPU 99%, dec avg/max 1126/66031 µs, loop max 75 ms (libmad: 835 ms).
- Two Helix vs libmad differences needed fixes in `AudioPlayer`:
  - `AudioGeneratorMP3a::stop()` is a no-op after a natural end, so the I2S channel was never freed. The next `begin()` hit `i2s_new_channel` "no available channel" and reset the board. Fix: `out.stop()` after `mp3.stop()`.
  - Helix never calls `file->loop()`, so the 32 KB buffer was never topped up in the background. It drained and the stream stalled. Fix: `buffer->loop()` after each `mp3.loop()`, inside the timed region.

**Measurement step 1 — Helix, 192 kbps, `-Os`** (2026-12-03, same album as step 2, protocol driven over serial by script):

| Protocol | Mode | Underruns | Min free heap | Avg kbps | TTFA (ms) | Max loop (ms) | Dec avg/max (µs) | Decode CPU % | Failures |
|---|---|---|---|---|---|---|---|---|---|
| A idle 10 min | baseline | 294 (9:51 played) | 102,056 | 183 | 2993 / 2849 | 76 | 1096 / 75,328 | 99 | 0 |
| B browsing | baseline | 2178 in 1:49 | 104,176 | 146 | 2729 | 3223 | 1042 / 65,285 | 99 | 0 |
| A idle 10 min | task | 355 (9:51 played) | 92,940 | 183 | 2620 / 2703 | 338 | 13,087 / 70,248 | 98 | 0 |
| B browsing | task | 97 in 2:16 | 45,376 | 182 | 2624 | 1822 | 14,139 / 62,398 | 98 | 0 |

RSSI: baseline A -35, B -75 dBm. Task A -63, B -57 dBm.

- Helix at `-Os` is slower than libmad on the C6: ~30 underruns/min idle (libmad ~1.4/min in SPEC 03). Decode CPU stays at 98–99%. Helix's speed comes from ARM assembly, and on RISC-V it falls back to generic C.
- UI responsiveness is much better in baseline: max loop 76 ms idle (libmad 1224 ms), because Helix decodes one frame per `loop()` call.
- Baseline B: 10/10 fetches OK, but audio stops during each fetch, the same as SPEC 03.
- Task B: audio keeps playing, but the UI starves. Keys are handled tens of seconds late, only 2 fetches started in ~80 s of browsing, and both failed with a TLS handshake error (`-80`). Min heap 45 KB with two TLS sessions.
- Dec avg is ~13 ms in task mode vs ~1 ms in baseline. The task sleeps between calls, so each `mp3.loop()` decodes several frames to refill DMA. Calls are fewer and longer, which is why only the CPU % compares across modes.

**Step 5 — `-O2`:** flash 1,494,024 → 1,541,066 bytes (+47 KB, 46.1% of the app partition), static RAM unchanged (136,660). The verbose build shows `-O2` and no `-Os` on both project and library objects. No new warnings: the four `-Wvolatile` warnings were there before SPEC 04.

**Measurement step 2 — Helix, 192 kbps, `-O2`** (2026-12-03, same album, scripted protocol):

| Protocol | Mode | Underruns | Min free heap | Avg kbps | TTFA (ms) | Max loop (ms) | Dec avg/max (µs) | Decode CPU % | Failures |
|---|---|---|---|---|---|---|---|---|---|
| A idle 10 min | baseline | 92 (9:58 played) | 104,240 | 185 | 2525 / 2253 | 75 | 725 / 68,151 | 97 | 0 |
| B browsing | baseline | 1928 in 1:53 | 102,044 | 152 | 2373 | 2898 | 801 / 62,796 | 97 | 0 |
| A idle 10 min | task | 149 (9:53 played) | 92,612 | 184 | 2602 / 2661 | 245 | 9039 / 63,448 | 95 | 0 |
| B browsing | task | 43 in 2:17 | 45,508 | 184 | 2174 | 1498 | 9851 / 68,024 | 96 | 0 |

RSSI -33 to -36 dBm in all four runs.

- `-O2` vs `-Os` (Helix): idle underruns drop 294 → 92 (baseline) and 355 → 149 (task). Decode CPU drops 2–3 points. It still misses the 0-underrun bar, so measurement step 3 (128 kbps) runs.
- Baseline is still ahead of task mode in idle A (92 vs 149) and in browsing reliability (10/10 fetches OK). Audio stops during fetches.
- Task B: audio keeps going (43 underruns), but all 3 fetches that started failed with TLS `-80`, and keys lag tens of seconds.
- The smoke clip and the SPEC 02 browse keys work at `-O2` (no regression).

**Measurement step 3 — Helix, 128 kbps, `-O2`** (2026-12-04, same album, scripted protocol):

| Protocol | Mode | Underruns | Min free heap | Avg kbps | TTFA (ms) | Max loop (ms) | Dec avg/max (µs) | Decode CPU % | Failures |
|---|---|---|---|---|---|---|---|---|---|
| A idle 10 min | baseline | 41 (10:07 played) | 104,276 | 125 | 2303 / 2602 | 75 | 506 / 66,654 | 94 | 0 |
| B browsing | baseline | 2160 in 1:51 | 103,952 | 100 | 2368 | 2994 | 480 / 860,099 | 95 | 0 |
| A idle 10 min | task | 26 (9:58 played) | 92,612 | 124 | 2692 / 2655 / 2656 | 207 | 6537 / 63,240 | 91 | 0 |
| B browsing | task | 13 in 2:20 | 45,256 | 125 | 2231 | 696 | 7381 / 63,911 | 92 | 0 |

RSSI: baseline A -36, B -60 dBm. Task A -60 to -64, B -59 dBm.

- 128 vs 192 kbps (`-O2`): idle underruns drop 92 → 41 (baseline) and 149 → 26 (task). Decode CPU drops 3–4 points. Still not 0 in either mode.
- Baseline B: 9/10 fetches OK (1 `BadResponse`), and audio stops during fetches. The 860 ms decode max happened during that window.
- Task B: audio keeps going (13 underruns), but all 4 fetches that started failed with TLS `-80`, and keys lag tens of seconds.
- Task A exposed a pre-SPEC 04 race: track 2 started and the UI skipped to track 3 42 ms later. `isRunning()` reads `running || pending`. Reading `running` (still false while connecting) and then `pending` (already cleared once `doPlay` has set `running`) can see a false gap. Not fixed here (out of scope).

**Protocol C — final config** (Helix, 128 kbps, `-O2`, baseline, 2026-12-04, RSSI -35 dBm): paused at 0:23 for 60 s. Position stayed at 0:23, with 0 underruns while paused. The connection survived (no drop or restart logged), and resume continued from 0:23. 7 underruns in 0:48 of playback after resuming, the same rate as protocol A. Min free heap 104,248. TTFA 2205 ms.

**Verdict: fail.** No configuration meets the SPEC 03 bar of 0 underruns in protocol A. Every configuration completes protocol B without a crash and keeps min free heap ≥ 20 KB (lowest: 45 KB in task mode).

Idle underruns per ~10 min (protocol A):

| Config | Baseline | Task |
|---|---|---|
| libmad, 192, `-Os` (SPEC 03) | 15 | 49 |
| Helix, 192, `-Os` | 294 | 355 |
| Helix, 192, `-O2` | 92 | 149 |
| Helix, 128, `-O2` | 41 | 26 |

- Helix is slower than libmad on the C6: its speed comes from ARM assembly, and on RISC-V it runs generic C. `-O2` and 128 kbps together recover most of that loss, but not all, and decode CPU stays at 91–95%.
- What did help: UI responsiveness. Baseline loop max is 75 ms (libmad: 1224 ms), because Helix decodes one frame per `loop()` call.
- **C6 insufficient, consider ESP32-S3** for HTTPS streaming with no underruns. The hardware decision is outside this spec.

Defaults set:

- `kAudioTask = false` (baseline). Browsing works (9/10 fetches at 128 kbps), and the UI responds within 75 ms idle, at the cost of audio stopping during fetches. Task mode has fewer idle underruns (26 vs 41), but every fetch during playback fails (TLS `-80`) and keys lag tens of seconds.
- `kStreamMaxBitRate = 128`. It gives the fewest underruns in every mode. 192 kbps fails the bar too, and underruns more.
- Decoder: Helix, as the spec decided, although libmad at 192 / `-Os` had fewer idle underruns (15). Reverting would need a spec change.

Follow-ups for future specs: fix the `isRunning()` read order (`pending || running`). Offline SD playback on the C6 (no TLS) to measure decode-only headroom. Or move to the ESP32-S3.

**Rerun of protocol A** (2026-12-25, commits `eb42b2e` / `a772512`, baseline, Helix, `-O2`, same album, same Waveshare board):

| Kbps | Played | Underruns while data arrived | Min free heap | TTFA (ms) | Max loop (ms) | Decode CPU % | Failures |
|---|---|---|---|---|---|---|---|
| 192 | 10:03 | 0 | 94,796 | 1096 / 1137 | 41 | 59 | 0 |
| 128, run 1 | 1:25 | 0 | 94,792 | 1057 | 5015 (stall) | 58–60 | 1 (stall) |
| 128, run 2 | 7:14 | 0 | 94,548 | 1056 / 1099 | 5015 (stall) | 58 | 1 (stall) |

RSSI at track start: 192 -58 dBm, 128 -66 to -70 dBm. Each stall added about 380 underruns while the main loop waited 5 s for data.

- The decode load is far below the original 94–97%, with the same bitrate settings and library version. The reason isn't known, so the original numbers aren't explained, only not reproduced.
- **The "C6 insufficient, consider ESP32-S3" verdict no longer holds for decoding speed**: 192 kbps meets the 0-underrun bar. 128 never completed 10 min because of the stalls, which are a connection problem (see `docs/known-issues.md`).
