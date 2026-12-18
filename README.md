# esMP32

An ESP32-C6 MP3 player that streams music from a [Navidrome](https://www.navidrome.org/) server (Subsonic API), with offline playback from an SD card.

> **Status:** early development. Display, UI, Navidrome streaming and MP3 playback work ([specs/](specs/)); SD playback in progress.

## Hardware

- [MuseLab nanoESP32-C6](https://github.com/wuxx/nanoESP32-C6): ESP32-C6-WROOM-1, 4 MB flash, no PSRAM, CH343 USB-serial.
- GC9A01 1.28" round TFT (240x240, SPI 40 MHz) on header J6. External microSD SPI module planned.
- GY-PCM5102A I2S DAC board. MP3 is decoded in software and sent over I2S.
- Push buttons.

Board details and pinout: [docs/board.md](docs/board.md).

## Build

Requires [PlatformIO](https://platformio.org/). The project uses the [pioarduino](https://github.com/pioarduino/platform-espressif32) platform, because the official one lacks ESP32-C6 support for Arduino 3.x.

```sh
pio run                 # build
pio run -t upload       # flash
pio device monitor      # serial monitor, 115200 baud
```

On Windows, if the output crashes with a `UnicodeEncodeError`, set `PYTHONIOENCODING=utf-8` first.

## Project layout

```
src/          firmware source
specs/        feature specs (what gets built, and why)
docs/         board notes and setup log
platformio.ini
```

## References

- [Navidrome Subsonic API](https://www.navidrome.org/docs/developers/subsonic-api/)
- Prior art: [gusocosta/ESP32_MP3_Player](https://github.com/gusocosta/ESP32_MP3_Player), [FireMask/OpenPlayer](https://github.com/FireMask/OpenPlayer)

## License

[MIT](LICENSE)
