#pragma once

// Mounts the SD card on the SPI bus LovyanGFX already set up (global `SPI`, shared with the LCD).
// Call after lcd.init(). false = no card or unreadable (exFAT, wiring): show "No SD card".
bool sdMount();
