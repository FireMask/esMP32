#include <Arduino.h>

#include "Display.h"
#include "FakeLibrary.h"

Display lcd;

void printLibrary() {
  for (uint8_t a = 0; a < kLibraryCount; a++) {
    const Album& album = kLibrary[a];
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
  lcd.init();
  lcd.setBrightness(200);
  lcd.fillScreen(TFT_RED);
  printLibrary();
}

void loop() {
  Serial.println("esMP32 alive");
  delay(1000);
}
