#include <Arduino.h>

#include "Ascii.h"
#include "Display.h"
#include "FakeLibrary.h"
#include "Ui.h"

Display lcd;
Ui ui(lcd);

void printLibrary() {
  for (uint8_t a = 0; a < kLibraryCount; a++) {
    const FakeAlbum& album = kLibrary[a];
    Serial.printf("%s - %s\n", album.artist, album.title);
    for (uint8_t t = 0; t < album.trackCount; t++) {
      const Track& track = album.tracks[t];
      Serial.printf("  %u. %s (%u:%02u)\n", t + 1, track.title, track.durationSec / 60,
                    track.durationSec % 60);
    }
  }
}

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 2000) {}  // USB CDC reconnects after reset; don't lose boot output
  toAsciiSelfCheck();
  lcd.init();
  lcd.setBrightness(200);
  ui.begin();
  printLibrary();
  Serial.printf("Free heap: %u bytes\n", ESP.getFreeHeap());
}

void loop() {
  // Non-blocking: one char per key, no Enter needed
  while (Serial.available()) ui.handleKey(Serial.read());
  ui.update();
}
