# Board details

Read from the connected board with esptool v5.6.0 (2026-12-17). Previous board (Waveshare ESP32-C6-LCD-1.47, C6FH8, 8 MB, ST7789 172x320) is in git history.

## Chip

| | |
|---|---|
| Board | MuseLab nanoESP32-C6 v1.0 ([repo](https://github.com/wuxx/nanoESP32-C6), schematic `hardware/nanoESP32C6.pdf`) |
| Module | ESP32-C6-WROOM-1 (N4) |
| Chip | ESP32-C6 (QFN40), revision v0.2 |
| CPU | RISC-V single core, 160 MHz + LP core |
| Radio | Wi-Fi 6, BT 5 (LE), IEEE 802.15.4 (Zigbee/Thread) |
| Flash | 4 MB external (manufacturer 0x0b, device 0x4016) |
| PSRAM | none |
| Crystal | 40 MHz |

## USB / serial

- Two USB-C: CH343 USB-UART bridge (VID 0x1A86, PID 0x55D3, flashing/logs) and native ESP32-C6 USB (GPIO12/13)
- Windows: `USB-Enhanced-SERIAL CH343 (COM4)`, 115200 baud
- Auto-reset into bootloader via DTR/RTS

## Display

- External GC9A01 1.28" round TFT module, 240x240, SPI, 7 pins (VCC GND SCL SDA DC CS RST), no backlight pin
- 3.3 V power and logic
- LovyanGFX `Panel_GC9A01`, SPI 40 MHz, `invert = true` (calibration knobs). Tested 20/40/80 MHz OK on jumper wires (TESTESP32 screen test, 2026-12-17); 40 kept for margin, 80 is past GC9A01 spec

## Pinout

LCD signals on header J6, power from J1 (J6 has only 5V/GND). Avoid GPIO12/13 (native USB), 8 (LED), 9 (BOOT), 15 (strapping), 16/17 (UART0 console). Onboard: WS2812 RGB LED on GPIO8, BOOT button on GPIO9.

| Function | GPIO | Header pin | Module pin |
|---|---|---|---|
| SPI SCLK | 22 | J6-8 | LCD SCL, SD SCK |
| SPI MOSI | 21 | J6-9 | LCD SDA, SD MOSI |
| SPI MISO | 5 | J1-5 | SD MISO (unused until SD module is added) |
| LCD DC / CS / RST | 20 / 19 / 18 | J6-10 / 11 / 12 | |
| LCD GND / VCC | | J6-14 / J1-2 (3V3) | |
| SD CS | 4 | J1-4 | not connected yet |
| I2S BCK / LCK / DIN | 1 / 2 / 3 | J1-9 / J6-2 / J6-3 | PCM5102A |

Headers (schematic): J1 = 1 GND, 2 3V3, 3 EN, 4-7 IO4-7, 8 IO0, 9 IO1, 10 IO8, 11 IO10, 12 IO11, 13 IO12, 14 IO13, 15 5V. J6 = 1 GND, 2 IO2, 3 IO3, 4 TXD0/IO16, 5 RXD0/IO17, 6 IO15, 7 IO23, 8 IO22, 9 IO21, 10 IO20, 11 IO19, 12 IO18, 13 IO9, 14 GND, 15 5V.

## SD card

- **Not connected yet.** Firmware logs `SD: mount failed` at boot and continues without it
- Planned: external microSD SPI module, shares the SPI bus with the LCD
- Use a module that runs on 3.3 V (or has a regulator + level shifter fed from 5 V)
- Cards up to 32 GB, FAT32; Arduino SD has no exFAT

## Tools

- `python -m esptool --port COM4 flash-id`: chip/flash info

## Factory firmware backup (old Waveshare board only)

Full 8 MB flash dump: `backup/factory_fw_8MB.bin` (2026-12-01).
Restore: `python -m esptool --port COM3 write-flash 0 backup/factory_fw_8MB.bin`
