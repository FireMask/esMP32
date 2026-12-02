#pragma once

#include <stddef.h>
#include <stdint.h>

// SPEC 03 smoke test clip, built at compile time: MPEG-1 Layer III frames at 128 kbps,
// 44.1kHz stereo, all-zero side info and main data, so it decodes to silence.
// 77 frames x 1152 samples / 44100 Hz = ~2.01s.
constexpr size_t kSmokeFrameLen = 417;  // 144 * 128000 / 44100, no padding
constexpr size_t kSmokeFrames = 77;

struct SmokeMp3 {
  uint8_t bytes[kSmokeFrames * kSmokeFrameLen];
  constexpr SmokeMp3() : bytes{} {
    for (size_t f = 0; f < kSmokeFrames; f++) {
      uint8_t* h = bytes + f * kSmokeFrameLen;
      h[0] = 0xFF;  // sync
      h[1] = 0xFB;  // sync, MPEG-1, Layer III, no CRC
      h[2] = 0x90;  // 128 kbps, 44.1kHz, no padding
      h[3] = 0x00;  // stereo
    }
  }
};

constexpr SmokeMp3 kSmokeMp3{};  // constexpr: lands in flash, no RAM
