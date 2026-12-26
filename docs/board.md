# Board details

Read from the connected board with esptool v5.7.0 and its serial boot log (2026-12-01).

## Chip

| | |
|---|---|
| Chip | ESP32-C6FH8 (QFN32), revision v0.2 |
| CPU | RISC-V single core, 160 MHz + LP core |
| Radio | Wi-Fi 6, BT 5 (LE), IEEE 802.15.4 (Zigbee/Thread) |
| Flash | 8 MB embedded (manufacturer 0x20, device 0x4017), DIO mode |
| PSRAM | none |
| SRAM | ~268 KB total, ~228 KB free at boot (factory demo) |
| Crystal | 40 MHz |

## USB / serial

- Native USB-Serial/JTAG (VID 0x303A, PID 0x1001), no USB-UART bridge chip
- Windows: `USB Serial Device (COM3)`, 115200 baud
- Opening the port with DTR set resets the board

## Display

- 1.47" ST7789, 262K colours
- Resolution **172x320** (portrait)

## Pinout

From the [Waveshare docs](https://docs.waveshare.com/ESP32-C6-LCD-1.47). LCD and SD share the SPI bus.

| Function | GPIO |
|---|---|
| SPI MOSI / SCLK / MISO | 6 / 7 / 5 |
| LCD CS / DC / RST / backlight | 14 / 15 / 21 / 22 |
| SD CS | 4 |
| RGB LED | 8 |

Working LovyanGFX settings: SPI 40 MHz, `offset_x = 34`, `invert = true`.

## SD card

- Onboard slot, SPI mode (the C6 has no SDMMC host), a few MB/s at most
- Tested: 8 GB SDHC, FAT32 ✓
- Cards up to 32 GB work as-is. Larger (SDXC/exFAT) cards must be reformatted to FAT32; Arduino SD has no exFAT

## I2S DAC (GY-PCM5102A)

Tested 2026-12-25: stereo playback from Navidrome, 0 underruns at 128 kbps.

In the DAC header's pin order (DIN comes **before** LRCK, but goes to the higher GPIO):

| DAC pin | Connect to |
|---|---|
| SCK | GND, on the DAC board (no master clock from the ESP32: the DAC uses its internal PLL) |
| BCK | GPIO1 |
| DIN | GPIO3 |
| LRCK | GPIO2 |
| GND | GND |
| VIN | 5V |

Config pads on the back (middle pad joined to one side; with the header on top, L = top, H = bottom). Our board (V1328) came with them open:

| Pads | Function | Level |
|---|---|---|
| H1L | FLT (filter) | L |
| H2L | DEMP (de-emphasis) | L |
| H3L | XSMT (soft mute) | **H** (low = muted) |
| H4L | FMT (I2S format) | L |

- Same thing with jumper wires on the side pins: XSMT to A3V3 (never 5V), FLT/DEMP/FMT to AGND
- Never join all three pads of a group: it shorts 3.3V to GND
- The jack is line level: use an amp or powered speakers. Earbuds are OK for a test
- Sound on one side only: check that the plug is pushed all the way in

## Factory demo firmware

Runs a RAM test, then mounts the SD card and cycles through `*.png` files in the card's root folder, plus a BLE test.

Image requirements (confirmed working):
- Exactly 172x320 PNG
- No transparency (flatten it onto a background)
- Small, ~5–15 KB (no PSRAM, so large PNGs fail to decode silently)

## Tools

- `python -m esptool --port COM3 flash-id`: chip/flash info

## Factory firmware backup

Full 8 MB flash dump: `backup/factory_fw_8MB.bin` (2026-12-01).
Restore: `python -m esptool --port COM3 write-flash 0 backup/factory_fw_8MB.bin`
