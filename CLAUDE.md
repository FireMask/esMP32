# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Status

Early stage: display verified; UI work per `specs/`. No tests yet. Git repo.

## Toolchain

PlatformIO with the pioarduino platform fork (Arduino-ESP32 3.x, required for ESP32-C6; the official espressif32 platform doesn't support it).

- Build: `pio run`
- Flash: `pio run -t upload`
- Serial monitor: `pio device monitor`

Libraries: ESP8266Audio (MP3 decode → I2S), LovyanGFX (ST7789), ArduinoJson (Subsonic API responses). Avoid ESP32-audioI2S: recent versions need PSRAM, which the C6 lacks.

## Project

ESP32-based MP3 player that consumes the Navidrome API (Subsonic-compatible) on a self-hosted server (URL configured per user, never hardcoded in the repo).

Requirements:
- Stream or cache tracks for playback on device.
- Download tracks for offline listening (SD card).

## References

- C/C++ conventions: `docs/conventions.md` (follow when writing code)
- Navidrome Subsonic API (endpoint support/quirks): https://www.navidrome.org/docs/developers/subsonic-api/
- Prior-art ESP32 MP3 players: https://github.com/gusocosta/ESP32_MP3_Player, https://github.com/FireMask/OpenPlayer

## Hardware

- ESP32-C6 dev board: 1.47" ST7789 LCD (262K color), WiFi 6/BT, onboard SD slot, RGB LED. Marketed for Arduino/LVGL. Verified specs (ESP32-C6FH8, 8MB flash, no PSRAM, 172x320, COM3) in `docs/board.md`.
- GY-PCM5102A I2S DAC board. MP3 is decoded in software on the ESP32 and sent over I2S (same approach as gusocosta/ESP32_MP3_Player). The UART MP3 module from the README can't play streamed audio, so it is not used.
- Push buttons for input.

Note: ESP32-C6 is RISC-V single-core; check library/framework support for C6 specifically before picking dependencies.
