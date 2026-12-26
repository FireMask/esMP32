#pragma once

#include <stdint.h>

// Reset on every track start, except failures (whole session)
struct StreamStats {
  uint32_t startMs = 0;       // millis() at play request
  uint32_t firstAudioMs = 0;  // 0 until first sample written; TTFA = firstAudioMs - startMs
  uint32_t underruns = 0;     // times I2S was starved
  uint32_t bytesIn = 0;       // bytes received from the network or SD
  uint32_t minFreeHeap = 0;   // lowest ESP.getFreeHeap() seen
  uint32_t maxLoopMs = 0;     // longest main-loop iteration
  uint8_t bufferFillPct = 0;  // last sample
  uint16_t failures = 0;      // stream errors this session (not reset per track)
  uint64_t decodeUsTotal = 0; // sum of time spent inside mp3.loop()
  uint32_t decodeCalls = 0;   // mp3.loop() calls; avg = decodeUsTotal / decodeCalls
  uint32_t decodeMaxUs = 0;   // longest single mp3.loop() call
};
