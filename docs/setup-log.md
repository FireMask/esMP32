# Setup log — 2026-12-01

Everything done to the board, PC, and project during first setup.

## 1. Board detection

- Board on **COM3** via native USB-Serial/JTAG (VID 0x303A, PID 0x1001). Windows driver OK.
- Read boot log over serial (115200). Factory demo running; reported "SD card initialization failed" (no card).
- Opening the port with DTR resets the board. Harmless.

## 2. esptool

- Installed: `python -m pip install --user esptool` (v5.7.0, Store Python 3.10).
- `python -m esptool --port COM3 flash-id`: **ESP32-C6FH8**, rev v0.2, 8 MB embedded flash, no PSRAM, 40 MHz crystal.
- Full specs in [board.md](board.md).

## 3. SD card + factory demo images

- Card: 8 GB SDHC, FAT32 → mounts OK.
- Demo found the PNGs but showed nothing. Cause: images were 1254x1254 / 2400x2400 (too big to decode with no PSRAM; one had transparency).
- Resized with .NET System.Drawing (no extra deps) to **172x320**, fit-to-width, centred on black, transparency flattened. 5–14 KB each.
  - Originals kept untouched; resized copies written to a separate folder.
- Result: images display on the board ✓

## 4. Project files

| File | Change |
|---|---|
| `docs/board.md` | New: verified board specs, display, SD, demo image rules |
| `platformio.ini` | `board_upload.flash_size` 4MB → **8MB** (board is FH8, not FH4) |
| `platformio.ini` | Added `board_build.partitions = default_8MB.csv` (default table only maps 4 MB) |
| `platformio.ini` | Added `-DARDUINO_USB_MODE=1` (see §6) |
| `CLAUDE.md` | Hardware line points to `docs/board.md` |
| `docs/setup-log.md` | This file |

## 5. PlatformIO install

- VS Code PlatformIO extension was already installed (`~\.platformio`, bundled Python 3.11.7). Not noticed at first.
- Mistake: also installed `platformio` via pip on Store Python 3.10. A build with it made pioarduino try to recreate `~\.platformio\penv` for 3.10. The rebuild failed halfway and left penv broken (no `pyvenv.cfg`, empty Scripts).
- Fix:
  - Uninstalled the 3.10 `platformio`.
  - Closed VS Code (it locked penv files).
  - Rebuilt penv: `~\.platformio\python3\python.exe -m venv --clear ~\.platformio\penv`, then `pip install platformio` in it → **PlatformIO Core 6.2.0**.
- User PATH: added `~\.platformio\penv\Scripts` (for `pio`) and the Python 3.10 user Scripts folder (for `esptool`). Takes effect in new terminals.

## 6. First build

Issues hit, in order:
1. **penv deps failed**: fixed by the penv rebuild (§5).
2. **Missing `framework-arduinoespressif32-libs\esp32c6\pioarduino-build.py`**: an old partial download had only esp32/c3/c5. Deleted `~\.platformio\packages\framework-arduinoespressif32-libs` and PlatformIO downloaded it again.
3. **`'USBSerial' was not declared`** (in ESP8266Audio): `ARDUINO_USB_CDC_ON_BOOT=1` without `ARDUINO_USB_MODE=1` maps `Serial` to native USB OTG, which the C6 lacks. Added `-DARDUINO_USB_MODE=1`, so `Serial` uses HWCDCSerial (HW USB-Serial/JTAG).

Result: `pio run` **SUCCESS**. RAM 5.1% (16.6 KB / 320 KB), Flash 9.9% (332 KB / 3.2 MB app partition).

## Not done yet

- Nothing flashed. The first `pio run -t upload` will likely erase the factory demo (new partition table). SD contents are unaffected.
