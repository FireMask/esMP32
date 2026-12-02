#include <Arduino.h>

#include "Display.h"

Display lcd;

void setup() {
  Serial.begin(115200);
  lcd.init();
  lcd.setBrightness(200);
  lcd.fillScreen(TFT_RED);
}

void loop() {
  Serial.println("esMP32 alive");
  delay(1000);
}
