#pragma once

#include <stddef.h>
#include <stdint.h>

#include <freertos/FreeRTOS.h>

constexpr size_t kStreamBufferBytes = 32 * 1024;  // ~2s at 128 kbps; tune here
constexpr uint16_t kStreamMaxBitRate = 128;       // kbps, sent as maxBitRate; 192 underruns more on the C6 (SPEC 04)
constexpr uint16_t kDownloadMaxBitRate = 192;  // kbps; SD playback has 0 underruns up to 320 (SPEC 05)
constexpr uint32_t kStatsIntervalMs = 5000;
constexpr bool kAudioTask = false; // false = baseline (main loop), true = FreeRTOS task
constexpr uint32_t kAudioTaskStack = 10 * 1024;  // TLS handshake runs in it
constexpr UBaseType_t kAudioTaskPriority = 2;    // Arduino loopTask is 1
constexpr bool kAudioSmokeTest = true;  // play the embedded silent clip once at boot (SPEC 03 step 2)
