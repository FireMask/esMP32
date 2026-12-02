#pragma once

#include <LovyanGFX.hpp>

#include "pins.h"

// ST7789 172x320 panel on the Waveshare ESP32-C6-LCD-1.47
class Display : public lgfx::LGFX_Device {
public:
  Display() {
    auto b = bus.config();
    b.spi_host = SPI2_HOST;
    b.freq_write = 40000000;
    b.pin_sclk = kPinLcdSclk;
    b.pin_mosi = kPinLcdMosi;
    b.pin_miso = kPinLcdMiso;
    b.pin_dc = kPinLcdDc;
    bus.config(b);
    panel.setBus(&bus);

    auto p = panel.config();
    p.pin_cs = kPinLcdCs;
    p.pin_rst = kPinLcdRst;
    p.panel_width = 172;
    p.panel_height = 320;
    p.offset_x = 34;  // 172px panel sits centered in ST7789's 240 columns
    p.invert = true;  // calibration knob: flip if colors show inverted (red -> cyan)
    p.bus_shared = true;
    panel.config(p);

    auto l = light.config();
    l.pin_bl = kPinLcdBl;
    light.config(l);
    panel.setLight(&light);

    setPanel(&panel);
  }

private:
  lgfx::Panel_ST7789 panel;
  lgfx::Bus_SPI bus;
  lgfx::Light_PWM light;
};
