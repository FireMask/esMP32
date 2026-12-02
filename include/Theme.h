#pragma once

#include <LovyanGFX.hpp>

// Dark theme: black background, white text, teal accent
constexpr uint16_t kColorBg = lgfx::color565(0, 0, 0);
constexpr uint16_t kColorText = lgfx::color565(255, 255, 255);
constexpr uint16_t kColorTextDim = lgfx::color565(160, 160, 160);
constexpr uint16_t kColorAccent = lgfx::color565(0, 150, 136);
constexpr uint16_t kColorError = lgfx::color565(230, 80, 80);
constexpr uint16_t kColorTrack = lgfx::color565(60, 60, 60);  // unfilled progress bar

constexpr int16_t kScreenW = 172;
constexpr int16_t kScreenH = 320;
constexpr int16_t kPadX = 6;

constexpr int16_t kHeaderH = 30;
constexpr int16_t kListTop = kHeaderH + 4;
constexpr int16_t kRowH = 40;
constexpr uint8_t kVisibleRows = (kScreenH - kListTop) / kRowH;  // 7
