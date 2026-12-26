# esMP32

An ESP32-C6 MP3 player that streams music from a [Navidrome](https://www.navidrome.org/) server (Subsonic API), with offline playback from an SD card.

> **Status:** early development. Display, UI, Navidrome streaming and MP3 playback work ([specs/](specs/)), from Navidrome or from MP3 files on an SD card, and whole albums can be downloaded to it. Physical buttons are not done yet.

## Hardware

- [Waveshare ESP32-C6-LCD-1.47](https://docs.waveshare.com/ESP32-C6-LCD-1.47): ESP32-C6, 1.47" ST7789 LCD (172x320), SD slot, RGB LED.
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
