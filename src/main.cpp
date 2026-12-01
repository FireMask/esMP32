#include <Arduino.h>
#include <LovyanGFX.hpp>

// Waveshare ESP32-C6-LCD-1.47 pins: https://docs.waveshare.com/ESP32-C6-LCD-1.47
class LGFX : public lgfx::LGFX_Device {
  lgfx::Panel_ST7789 panel;
  lgfx::Bus_SPI bus;
  lgfx::Light_PWM light;

public:
  LGFX() {
    auto b = bus.config();
    b.spi_host = SPI2_HOST;
    b.freq_write = 40000000;
    b.pin_sclk = 7;
    b.pin_mosi = 6;
    b.pin_miso = 5;  // shared with SD
    b.pin_dc = 15;
    bus.config(b);
    panel.setBus(&bus);

    auto p = panel.config();
    p.pin_cs = 14;
    p.pin_rst = 21;
    p.panel_width = 172;
    p.panel_height = 320;
    p.offset_x = 34;  // 172px panel sits centered in ST7789's 240 columns
    p.invert = true;  // calibration knob: flip if colors show inverted (red -> cyan)
    p.bus_shared = true;
    panel.config(p);

    auto l = light.config();
    l.pin_bl = 22;
    light.config(l);
    panel.setLight(&light);

    setPanel(&panel);
  }
};

LGFX lcd;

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
