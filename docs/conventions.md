# C/C++ Conventions

Arduino-ESP32 3.x on ESP32-C6 (single core, no PSRAM, ~320KB RAM). Rules favor readability and predictable memory.

## Files & layout

- `src/` for `.cpp`, `include/` for `.h` (PlatformIO adds `include/` to the include path).
- One class or struct per header, file named after the type: `PlayerState` → `include/PlayerState.h` (+ `src/PlayerState.cpp` if it has non-trivial methods).
- Exception: tiny helper structs used only by one class may live in that class's header.
- Use `#pragma once` (no include guards).
- `main.cpp` stays thin: `setup()`/`loop()` wiring only.
- All pin numbers in `include/pins.h` as `constexpr`. No magic pin numbers elsewhere.
- Secrets/server URL in `include/secrets.h` (gitignored); commit `secrets.example.h`.

## Includes

Order, blank line between groups:
1. Own header (in `.cpp`)
2. Arduino / ESP-IDF / stdlib
3. Third-party libs
4. Project headers

Headers include only what they use; prefer forward declarations in headers, full include in `.cpp`.

## Naming

| Thing | Style | Example |
|---|---|---|
| Types (class/struct/enum) | PascalCase | `TrackInfo` |
| Functions, methods, variables | camelCase | `playNext()`, `trackCount` |
| Private members | camelCase, no prefix | `panel`, `bus` |
| Constants, `constexpr`, enum values | PascalCase with `k` prefix | `kVolumeMax`, `kPinSclk` |
| Macros (avoid) | UPPER_SNAKE | `ARDUINO_USB_MODE` |
| Files | match type name | `NavidromeClient.h` |

## Formatting

- 2-space indent, no tabs. Braces on same line.
- ~100 col soft limit.
- `public:` before `private:` in classes (readers care about the API first).

## Types & language

- `enum class` over plain `enum` / `#define` sets.
- `constexpr` over `#define` for constants.
- Fixed-width ints (`uint8_t`, `uint32_t`) for hardware/protocol values; `int` / `size_t` elsewhere.
- `struct` = plain data, public fields, no invariants. `class` = has invariants or owns resources.
- `const` by default: params passed as `const T&` when not trivially copyable, methods `const` when they don't mutate.
- No exceptions/RTTI reliance (disabled or costly on ESP32); return `bool` or an `enum class` status.

## Memory (no PSRAM: matters)

- No heap allocation inside `loop()` or audio paths. Allocate at startup, reuse.
- Avoid Arduino `String` in long-lived or hot code (fragments heap). Use fixed `char[]` buffers + `snprintf`.
- Size ArduinoJson docs explicitly; filter responses (`DeserializationOption::Filter`) to keep only needed fields.
- Large buffers static or member, not on stack (task stack is small, ~8KB).

## Runtime

- No `delay()` in `loop()` once audio runs: it starves the decoder. Use `millis()` timing.
- Debounce buttons in code, not with delays.
- Log via `log_i` / `log_w` / `log_e` (ESP32 log macros, level set by build flag) instead of raw `Serial.print`.

## Comments

- Explain *why*, not *what*. Hardware quirks and calibration knobs always get a comment (see `p.invert` in `main.cpp`).
- Link datasheets/docs for pin maps and magic numbers.
