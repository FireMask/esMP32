# SPEC 04 — Decoder CPU: Helix + -O2

> **Status:** Approved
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

- [ ] `pio run` builds with no new warnings in project files, with `-O2` active (`-Os` absent from the compile line).
- [ ] Boot log shows the CPU frequency.
- [ ] 5s line, `i` dump and track-end summary show decode avg/max µs, and the track-end summary shows decode CPU %.
- [ ] `AudioPlayer` uses `AudioGeneratorMP3a`, and `AudioGeneratorMP3` is no longer referenced in `src/` or `include/`.
- [ ] Results has a libmad decode-time reference (step 2).
- [ ] Results has A and B numbers in both modes for measurement steps 1 and 2, and for step 3 or a "skipped, step 2 passed" note.
- [ ] Results has C numbers for the final config in the winning mode.
- [ ] `kAudioTask` and `kStreamMaxBitRate` defaults match the final config, with the reason in Results.
- [ ] Verdict in Results states pass/fail against the SPEC 03 bar (0 underruns in A, B without crash, min free heap ≥ 20 KB). If fail, it says "C6 insufficient, consider ESP32-S3".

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
