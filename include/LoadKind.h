#pragma once

#include <stdint.h>

// What a pending or failed load was, so "d: retry" knows what to repeat
enum class LoadKind : uint8_t { None, Artists, Albums, Tracks, Download };
