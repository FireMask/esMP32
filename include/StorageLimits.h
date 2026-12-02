#pragma once

#include <stddef.h>
#include <stdint.h>

// Fixed capacities: all storage is static (no heap)
constexpr uint16_t kMaxArtists = 300;
constexpr uint8_t kMaxAlbums = 50;  // per artist
constexpr uint8_t kMaxTracks = 64;  // per album
constexpr size_t kIdLen = 40;       // Navidrome ids are 22-32 chars, + NUL
constexpr size_t kNameLen = 48;     // ASCII after conversion, cut to fit, + NUL
