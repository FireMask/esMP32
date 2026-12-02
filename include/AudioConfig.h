#pragma once

#include <stddef.h>
#include <stdint.h>

constexpr size_t kStreamBufferBytes = 32 * 1024;  // ~1.3s at 192 kbps; tune here
constexpr uint16_t kStreamMaxBitRate = 192;       // kbps, sent as maxBitRate
constexpr uint32_t kStatsIntervalMs = 5000;
constexpr bool kAudioTask = false;  // false = baseline (main loop), true = FreeRTOS task
constexpr bool kAudioSmokeTest = true;  // play the embedded silent clip once at boot (SPEC 03 step 2)
