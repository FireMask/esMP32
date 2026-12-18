#pragma once

#include <LovyanGFX.hpp>

#include "pins.h"

// GC9A01 1.28" round 240x240 module (7 pins, no backlight pin)
class Display : public lgfx::LGFX_Device {
public:
  Display() {
    auto b = bus.config();
    b.spi_host = SPI2_HOST;
    b.freq_write = 40000000;  // calibration knob: 80 MHz (C6 max) also works but is past GC9A01 spec; 20 MHz if glitches
    b.pin_sclk = kPinLcdSclk;
    b.pin_mosi = kPinLcdMosi;
    b.pin_miso = kPinLcdMiso;
    b.pin_dc = kPinLcdDc;
    bus.config(b);
    panel.setBus(&bus);

    auto p = panel.config();
    p.pin_cs = kPinLcdCs;
    p.pin_rst = kPinLcdRst;
    p.panel_width = 240;
    p.panel_height = 240;
    p.invert = true;  // calibration knob: flip if colors show inverted (red -> cyan)
    p.bus_shared = true;
    panel.config(p);

    setPanel(&panel);
  }

private:
  lgfx::Panel_GC9A01 panel;
  lgfx::Bus_SPI bus;
};
