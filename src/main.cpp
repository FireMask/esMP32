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
#ifdef SCREEN_TEST  // pio run -e screentest -t upload: cycle R/G/B/W/K forever, skip the app
  const uint16_t colors[] = {TFT_RED, TFT_GREEN, TFT_BLUE, TFT_WHITE, TFT_BLACK};
  const char* names[] = {"RED", "GREEN", "BLUE", "WHITE", "BLACK"};
  for (uint8_t i = 0;; i = (i + 1) % 5) {
    log_i("Screen test: %s", names[i]);
    lcd.fillScreen(colors[i]);
    delay(1000);
  }
#endif
  // SPEC 05 steps 1-2 smoke test; moves to the SD screen in step 3
  static SdLibrary sdLib;
  if (sdMount() && sdScan(sdLib)) {
    for (uint8_t i = 0; i < sdLib.count && i < 3; i++) log_i("SD: %s", sdLib.files[i].id);
  }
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
