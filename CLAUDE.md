# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Build & Flash Commands

All commands run from `ESP32-ClaudeMeter/` using the PlatformIO CLI (`pio`).

```bash
# Compile only
pio run

# Compile and upload to board
pio run --target upload

# Open serial monitor (115200 baud)
pio device monitor

# Compile, upload, and monitor in one step
pio run --target upload && pio device monitor

# Clean build artifacts
pio run --target clean
```

There are no tests — the `test/` directory is a PlatformIO scaffold placeholder.

## Architecture

The project is a **Wi-Fi-based Claude API token usage dashboard** running on the **ESP32-2432S028 ("Cheap Yellow Display")** board. The ESP32 directly polls `api.anthropic.com/v1/messages` every 60 seconds and reads rate-limit utilisation from the HTTP response headers — no host daemon or BLE is required.

Planned source split under `ESP32-ClaudeMeter/src/`:

| File | Responsibility |
|------|---------------|
| `main.cpp` | `setup()` / `loop()`, Wi-Fi init, polling timer |
| `claude_api.h/.cpp` | HTTPS POST to Claude API, header extraction, `UsageData` struct |
| `display.h/.cpp` | All TFT drawing via TFT_eSPI (`displaySplash`, `displayUsage`, `displayError`, `drawBar`) |
| `config.h` | Pin constants, timing constants |
| `include/secrets.h` | Wi-Fi SSID/password + Claude API key (gitignored) |

## TFT_eSPI Configuration

TFT_eSPI **must** be configured for the ILI9341 driver and CYD pin mapping. The correct approach is via `build_flags` in `platformio.ini` (avoids editing library source files). Required flags:

```ini
build_flags =
    -DUSER_SETUP_LOADED=1
    -DILI9341_DRIVER=1
    -DTFT_MISO=12 -DTFT_MOSI=13 -DTFT_SCLK=14 -DTFT_CS=15 -DTFT_DC=2 -DTFT_RST=-1 -DTFT_BL=21
    -DSPI_FREQUENCY=55000000
    -DSPI_READ_FREQUENCY=20000000
    -DSPI_TOUCH_FREQUENCY=2500000
```

Never edit `User_Setup.h` inside the library directory.

## Key Hardware Constraints

Two independent SPI buses are in use simultaneously:

- **HSPI** — TFT display (ILI9341): MOSI=13, MISO=12, SCK=14, CS=15, DC=2, BL=21
- **VSPI** — Touch (XPT2046) + SD card (shared bus, separate CS pins): Touch CS=33, IRQ=36, MOSI=32, MISO=39, SCK=25; SD CS=5

The RGB LED is **active-LOW** (GPIO 4=Red, 16=Green, 17=Blue). Write `LOW` to turn on, `HIGH` to turn off.

GPIO 34, 35, 36, 39 are **input-only** — do not configure them as outputs.

The backlight (GPIO 21) must be set `HIGH` before `tft.init()` or the screen will appear blank.

## Claude API Usage Data

Rate-limit utilisation is read from response headers on every API call:

- `anthropic-ratelimit-unified-5h-utilization` — float 0.0–1.0
- `anthropic-ratelimit-unified-5h-remaining` — tokens remaining in 5h window
- `anthropic-ratelimit-unified-5h-reset` — ISO 8601 reset timestamp

Use `HTTPClient::header(name)` to retrieve headers **before** calling `http.end()`. The minimal poll body uses `claude-haiku-4-5-20251001` with `max_tokens: 1` to minimise cost.

## Dependencies

Declared in `platformio.ini` `lib_deps` — PlatformIO installs them automatically on first build:

- `bodmer/TFT_eSPI` — ILI9341 display driver
- `paulstoffregen/XPT2046_Touchscreen` — resistive touch
- `bblanchon/ArduinoJson` — JSON parsing

Built-in ESP32 Arduino core libraries (no separate install): `WiFi.h`, `HTTPClient.h`, `WiFiClientSecure.h`.

## Secrets

`include/secrets.h` is gitignored. Create it locally before building:

```cpp
#pragma once
#define WIFI_SSID     "your_ssid"
#define WIFI_PASSWORD "your_password"
#define CLAUDE_API_KEY "sk-ant-..."
```
