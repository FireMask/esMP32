#pragma once

#include <stdint.h>

// Connect to the WiFi from secrets.h with auto-reconnect on. Blocks up to timeoutMs.
// Returns true at once if already connected.
bool wifiConnect(uint32_t timeoutMs);

// Radio off (SD playback). wifiConnect() turns it back on.
void wifiOff();
