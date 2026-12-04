#include <Arduino.h>

#include "Ascii.h"
#include "AudioPlayer.h"
#include "Display.h"
#include "SdLibrary.h"
#include "Ui.h"

Display lcd;
AudioPlayer player;
Ui ui(lcd, player);

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 2000) {}  // USB CDC reconnects after reset; don't lose boot output
  toAsciiSelfCheck();
  lcd.init();
  lcd.setBrightness(200);
  sdMount();  // SPEC 05 step 1 smoke test; moves to the SD screen in step 3
  ui.begin();
  player.begin();
  log_i("Free heap: %u bytes, CPU %lu MHz", ESP.getFreeHeap(), getCpuFrequencyMhz());
}

void loop() {
  const uint32_t start = millis();
  // Non-blocking: one char per key, no Enter needed
  while (Serial.available()) ui.handleKey(Serial.read());
  ui.update();
  player.loop();
  player.recordLoop(start);
}
