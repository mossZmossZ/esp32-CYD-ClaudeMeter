# ESP32 CYD Claude Meter — Project Instruction Guide

A Claude Code token-usage dashboard running on the **ESP32-2432S028** ("Cheap Yellow Display") — inspired by [Clawdmeter](https://github.com/HermannBjorgvin/Clawdmeter).

---

## Table of Contents

1. [Project Overview](#1-project-overview)
2. [Hardware: ESP32-2432S028 (CYD)](#2-hardware-esp32-2432s028-cyd)
3. [Display Controller: ILI9341](#3-display-controller-ili9341)
4. [Touch Controller: XPT2046](#4-touch-controller-xpt2046)
5. [Complete Pin Reference](#5-complete-pin-reference)
6. [Tech Stack](#6-tech-stack)
7. [Required Libraries](#7-required-libraries)
8. [Development Environment Setup](#8-development-environment-setup)
9. [Library Configuration (TFT_eSPI)](#9-library-configuration-tft_espi)
10. [How It Works — Architecture](#10-how-it-works--architecture)
11. [Claude API — Usage Headers](#11-claude-api--usage-headers)
12. [Project File Structure](#12-project-file-structure)
13. [Template Code Guide](#13-template-code-guide)
14. [Differences from Original Clawdmeter](#14-differences-from-original-clawdmeter)
15. [Troubleshooting](#15-troubleshooting)
16. [Touch Sensor — Implementation Notes](#16-touch-sensor--implementation-notes)
17. [Touch Calibration System](#17-touch-calibration-system)
18. [UI Gestures & Navigation](#18-ui-gestures--navigation)
19. [Settings Screen & Confirmation Dialogs](#19-settings-screen--confirmation-dialogs)
20. [Credits & References](#20-credits--references)

---

## 1. Project Overview

This project displays your **Claude Code token usage and rate-limit status** on a 2.8-inch LCD desk gadget. The ESP32 connects to your Wi-Fi, periodically polls the Anthropic Claude API (reading rate-limit headers), and renders a live dashboard.

**Key features:**
- Shows 5-hour session utilization & reset time
- Shows weekly usage & reset time
- Runs entirely on the CYD board — no BLE daemon required (Wi-Fi only)
- Built with **Arduino framework** in C++ (PlatformIO or Arduino IDE)

---

## 2. Hardware: ESP32-2432S028 (CYD)

> The board is commonly sold as **"ESP32 2.8 inch TFT Touch Screen"** or **"Cheap Yellow Display (CYD)"** on AliExpress/Amazon. Model numbers vary slightly: `2432S028`, `2432S028R`, `2432S028C`.

### Core Specifications

| Parameter | Value |
|-----------|-------|
| MCU | ESP32-WROOM-32 (dual-core Xtensa LX6) |
| CPU Frequency | 240 MHz (max) |
| Flash | 4 MB QSPI SPI Flash |
| SRAM | 520 KB |
| ROM | 448 KB |
| Wi-Fi | 802.11 b/g/n (2.4 GHz) |
| Bluetooth | v4.2 BR/EDR + BLE |
| Operating Voltage | 3.3 V (logic), 5 V (USB input) |
| USB Connector | Micro-USB |
| USB-UART Bridge | CH340C (install driver separately on Windows) |
| Typical Current Draw | ~115 mA (backlight at full brightness) |
| Dimensions | 86 × 50 mm |

### On-board Peripherals

| Peripheral | Detail |
|------------|--------|
| Display | 2.8" TFT LCD, 240 × 320 px, 65k colours |
| Display Driver | ILI9341 |
| Touch Panel | Resistive, single-touch |
| Touch Controller | XPT2046 |
| micro-SD slot | Up to 32 GB (shared VSPI bus) |
| RGB Status LED | Active-LOW (common-cathode style) |
| Light Sensor | LDR on ADC1 |
| Speaker Output | 2-pin JST, amplified by PAM8002A (3 W) |
| Buttons | BOOT (GPIO 0), RESET (EN) |

### Connectors

| Connector | Pins | Purpose |
|-----------|------|---------|
| P1 | VIN, TX, RX, GND | UART0 / external power |
| P3 | GND, GPIO 35, GPIO 22, GPIO 21 | Extra GPIOs |
| CN1 | GND, GPIO 22 (SCL), GPIO 27 (SDA), 3V3 | I²C header |
| P4 | GPIO 26, GND | Speaker |

---

## 3. Display Controller: ILI9341

The on-board TFT display is driven by the **ILI9341** controller IC.

| Parameter | Value |
|-----------|-------|
| Interface | SPI (HSPI on this board) |
| Resolution | 240 × 320 pixels |
| Colour Depth | 16-bit (RGB565) |
| Max SPI Clock | 80 MHz (TFT_eSPI default: 55 MHz, safe: 40 MHz) |
| Backlight Control | PWM via GPIO 21 (active-HIGH) |
| View Angle | ≥ 80° (all directions) |
| Supply Voltage | 2.4 V – 3.3 V |

**SPI Pin Mapping (HSPI):**

| Signal | GPIO |
|--------|------|
| MOSI | 13 |
| MISO | 12 |
| SCK | 14 |
| CS | 15 |
| DC (Data/Command) | 2 |
| RST | Built into ESP32 reset |
| Backlight | 21 |

> Official ILI9341 datasheet: search "ILI9341 datasheet PDF ILITEK" — distributed by ILITEK, version V1.11.

---

## 4. Touch Controller: XPT2046

The resistive touch panel is managed by the **XPT2046** ADC controller.

| Parameter | Value |
|-----------|-------|
| Interface | SPI (VSPI, shared with SD card) |
| Resolution | 12-bit ADC |
| Supply Voltage | 2.2 V – 3.6 V |
| Channels | X, Y, Z1, Z2 (pressure), temperature, VBAT |

**SPI Pin Mapping (VSPI):**

| Signal | GPIO |
|--------|------|
| MOSI | 32 |
| MISO | 39 (input-only) |
| SCK | 25 |
| CS | 33 |
| IRQ | 36 (input-only) |

> The SD card shares VSPI but uses a different CS pin (GPIO 5). All three (touch, SD, shared SPI) can coexist when CS pins are managed correctly.

---

## 5. Complete Pin Reference

| GPIO | Function | Notes |
|------|----------|-------|
| 2 | TFT DC | Display data/command select |
| 4 | RGB LED Red | Active-LOW |
| 5 | SD CS | micro-SD chip select |
| 12 | TFT MISO | HSPI |
| 13 | TFT MOSI | HSPI |
| 14 | TFT SCK | HSPI |
| 15 | TFT CS | HSPI |
| 16 | RGB LED Green | Active-LOW |
| 17 | RGB LED Blue | Active-LOW |
| 18 | SD SCK | VSPI |
| 19 | SD MISO | VSPI |
| 21 | TFT Backlight | PWM, active-HIGH |
| 22 | I²C SCL / Free GPIO | CN1 header |
| 23 | SD MOSI | VSPI |
| 25 | Touch SCK | VSPI |
| 26 | Speaker | PAM8002A amp input |
| 27 | I²C SDA / Free GPIO | CN1 header |
| 32 | Touch MOSI | VSPI |
| 33 | Touch CS | VSPI |
| 34 | LDR (Light Sensor) | ADC1, input-only |
| 35 | Free GPIO | Input-only |
| 36 | Touch IRQ | Input-only |
| 39 | Touch MISO | Input-only |

---

## 6. Tech Stack

| Layer | Technology |
|-------|-----------|
| Language | C++ (Arduino-flavored) |
| Framework | Arduino (via PlatformIO or Arduino IDE) |
| IDE | VS Code + PlatformIO **or** Arduino IDE 2.x |
| Display Library | TFT_eSPI by Bodmer |
| Touch Library | XPT2046_Touchscreen by Paul Stoffregen |
| HTTP Client | HTTPClient (built into ESP32 Arduino core) |
| JSON Parsing | ArduinoJson by Benoit Blanchon |
| Wi-Fi | WiFi.h (built into ESP32 Arduino core) |

---

## 7. Required Libraries

Install all of the following via PlatformIO Library Manager or Arduino IDE Library Manager:

| Library | Author | Purpose |
|---------|--------|---------|
| `TFT_eSPI` | Bodmer | ILI9341 display driver |
| `XPT2046_Touchscreen` | Paul Stoffregen | Resistive touch input |
| `ArduinoJson` | Benoit Blanchon | Parse API JSON responses |

The following are included in the **ESP32 Arduino core** (no separate install needed):

- `WiFi.h` — Wi-Fi connection
- `HTTPClient.h` — HTTP/HTTPS requests
- `WiFiClientSecure.h` — TLS for HTTPS to Anthropic API

### PlatformIO `platformio.ini`

```ini
[env:esp32dev]
platform = espressif32
board = esp32dev
framework = arduino
monitor_speed = 115200

lib_deps =
    bodmer/TFT_eSPI @ ^2.5.43
    paulstoffregen/XPT2046_Touchscreen @ ^1.4.0
    bblanchon/ArduinoJson @ ^7.0.0

build_flags =
    -DUSER_SETUP_LOADED=1
    -DILI9341_DRIVER=1
    -DTFT_MISO=12
    -DTFT_MOSI=13
    -DTFT_SCLK=14
    -DTFT_CS=15
    -DTFT_DC=2
    -DTFT_RST=-1
    -DTFT_BL=21
    -DLOAD_GLCD=1
    -DLOAD_FONT2=1
    -DLOAD_FONT4=1
    -DLOAD_FONT6=1
    -DLOAD_FONT7=1
    -DLOAD_FONT8=1
    -DLOAD_GFXFF=1
    -DSMOOTH_FONT=1
    -DSPI_FREQUENCY=55000000
    -DSPI_READ_FREQUENCY=20000000
    -DSPI_TOUCH_FREQUENCY=2500000
```

> Using `build_flags` to configure TFT_eSPI avoids editing library files manually.

---

## 8. Development Environment Setup

### Option A: PlatformIO (Recommended)

1. Install [VS Code](https://code.visualstudio.com/) and the **PlatformIO IDE** extension.
2. Clone or open this repo as a PlatformIO project.
3. PlatformIO auto-installs all `lib_deps` on first build.
4. Connect the CYD board via micro-USB.
5. Install the **CH340 driver** if Windows does not recognize the COM port.
   - Download from: https://www.wch-ic.com/downloads/CH341SER_EXE.html
6. Click **Upload** (→ arrow in the bottom toolbar).

### Option B: Arduino IDE 2.x

1. Install Arduino IDE 2.x.
2. Add ESP32 board support:
   - File → Preferences → Additional Boards Manager URLs:
     ```
     https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json
     ```
   - Tools → Board → Boards Manager → search "esp32" → install **esp32 by Espressif**.
3. Install libraries via Sketch → Include Library → Manage Libraries:
   - `TFT_eSPI`, `XPT2046_Touchscreen`, `ArduinoJson`
4. Configure TFT_eSPI (see Section 9 below).
5. Select board: **Tools → Board → ESP32 Dev Module**
6. Select correct COM port and upload.

---

## 9. Library Configuration (TFT_eSPI)

TFT_eSPI requires a hardware configuration. If you are **not** using the `build_flags` approach in PlatformIO, edit `User_Setup.h` inside the library folder.

Path (Arduino IDE): `~/Documents/Arduino/libraries/TFT_eSPI/User_Setup.h`

Replace its contents with (or ensure these lines are set):

```cpp
#define ILI9341_DRIVER

#define TFT_MISO 12
#define TFT_MOSI 13
#define TFT_SCLK 14
#define TFT_CS   15
#define TFT_DC    2
#define TFT_RST  -1   // Connected to ESP32 RST
#define TFT_BL   21   // Backlight pin

#define LOAD_GLCD
#define LOAD_FONT2
#define LOAD_FONT4
#define LOAD_FONT6
#define LOAD_FONT7
#define LOAD_FONT8
#define LOAD_GFXFF
#define SMOOTH_FONT

#define SPI_FREQUENCY       55000000
#define SPI_READ_FREQUENCY  20000000
#define SPI_TOUCH_FREQUENCY  2500000
```

> **PlatformIO users:** Use the `build_flags` in `platformio.ini` instead — never edit library source files.

---

## 10. How It Works — Architecture

```
[ESP32 CYD Board]
       |
       | Wi-Fi (HTTPS)
       |
[Anthropic API]  ←── tiny 1-token request every 60 s
       |
   Response Headers:
   anthropic-ratelimit-unified-5h-utilization
   anthropic-ratelimit-unified-5h-remaining
   anthropic-ratelimit-tokens-remaining
   ...
       |
       ↓
[Parse headers with ArduinoJson / string parsing]
       |
       ↓
[Render on ILI9341 via TFT_eSPI]
  • 5h utilization bar
  • Weekly utilization bar
  • Reset countdown timer
  • Status indicator
```

### Flow

1. **Boot** — connect to Wi-Fi using stored SSID/password.
2. **Poll loop (every 60 s)** — send a minimal `POST /v1/messages` request with 1 token (cheapest Haiku model) using your Claude API key.
3. **Read headers** — extract rate-limit utilization from the HTTP response headers.
4. **Update display** — draw bars, percentages, and reset timers on the TFT.
5. **Sleep** — wait 60 seconds, repeat.

---

## 11. Claude API — Usage Headers

The Anthropic API returns rate-limit information in every response header.

| Header | Description |
|--------|-------------|
| `anthropic-ratelimit-unified-5h-utilization` | 5-hour window usage (0.0–1.0 float) |
| `anthropic-ratelimit-unified-5h-remaining` | Tokens remaining in 5h window |
| `anthropic-ratelimit-unified-5h-reset` | ISO 8601 timestamp of 5h window reset |
| `anthropic-ratelimit-tokens-limit` | Per-minute token limit |
| `anthropic-ratelimit-tokens-remaining` | Tokens remaining this minute |
| `anthropic-ratelimit-tokens-reset` | ISO 8601 timestamp of per-minute reset |
| `anthropic-ratelimit-requests-limit` | Requests allowed per minute |
| `anthropic-ratelimit-requests-remaining` | Requests remaining this minute |

**Minimal poll request (Arduino):**

```cpp
const char* CLAUDE_API_KEY = "sk-ant-...";

HTTPClient http;
http.begin("https://api.anthropic.com/v1/messages");
http.addHeader("x-api-key", CLAUDE_API_KEY);
http.addHeader("anthropic-version", "2023-06-01");
http.addHeader("content-type", "application/json");

String body = R"({
  "model": "claude-haiku-4-5-20251001",
  "max_tokens": 1,
  "messages": [{"role": "user", "content": "1"}]
})";

int code = http.POST(body);
// Read headers BEFORE http.end()
String utilization = http.header("anthropic-ratelimit-unified-5h-utilization");
String remaining   = http.header("anthropic-ratelimit-unified-5h-remaining");
String reset       = http.header("anthropic-ratelimit-unified-5h-reset");
http.end();
```

> Store your API key in a `secrets.h` file that is listed in `.gitignore` — never commit it.

---

## 12. Project File Structure

```
esp32-CYD-ClaudeMeter/
├── INSTRUCTION.md              ← This file
├── ESP32-ClaudeMeter/
│   ├── platformio.ini          ← PlatformIO config + TFT_eSPI build flags
│   ├── src/
│   │   ├── main.cpp            ← Entry point (setup + loop)
│   │   ├── display.h/.cpp      ← TFT drawing helpers
│   │   ├── claude_api.h/.cpp   ← HTTP polling + header parsing
│   │   └── config.h            ← Pin defines, timing constants
│   ├── include/
│   │   └── secrets.h           ← Wi-Fi SSID/password + API key (gitignored)
│   └── lib/                    ← Optional local library overrides
└── .gitignore
```

---

## 13. Template Code Guide

### `include/secrets.h`

```cpp
#pragma once

#define WIFI_SSID     "your_wifi_name"
#define WIFI_PASSWORD "your_wifi_password"
#define CLAUDE_API_KEY "sk-ant-api03-..."
```

### `src/config.h`

```cpp
#pragma once

// Display
#define TFT_WIDTH   240
#define TFT_HEIGHT  320
#define BL_PIN      21

// Touch (XPT2046 via VSPI)
#define TOUCH_CS    33
#define TOUCH_IRQ   36

// RGB LED (active-LOW)
#define LED_R 4
#define LED_G 16
#define LED_B 17

// Polling interval
#define POLL_INTERVAL_MS 60000UL
```

### `src/main.cpp` (skeleton)

```cpp
#include <Arduino.h>
#include <WiFi.h>
#include <TFT_eSPI.h>
#include "config.h"
#include "secrets.h"
#include "display.h"
#include "claude_api.h"

TFT_eSPI tft;

void setup() {
    Serial.begin(115200);

    // Backlight on
    pinMode(BL_PIN, OUTPUT);
    digitalWrite(BL_PIN, HIGH);

    tft.init();
    tft.setRotation(1);   // landscape
    tft.fillScreen(TFT_BLACK);

    displaySplash(tft);

    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    while (WiFi.status() != WL_CONNECTED) {
        delay(500);
        Serial.print(".");
    }
    Serial.println("\nWi-Fi connected: " + WiFi.localIP().toString());
}

void loop() {
    static unsigned long lastPoll = 0;

    if (millis() - lastPoll >= POLL_INTERVAL_MS) {
        lastPoll = millis();

        UsageData data = fetchClaudeUsage();
        if (data.success) {
            displayUsage(tft, data);
        } else {
            displayError(tft, "API error");
        }
    }
}
```

### `src/claude_api.h`

```cpp
#pragma once
#include <Arduino.h>

struct UsageData {
    bool    success;
    float   session5hUtilization;   // 0.0 – 1.0
    int     session5hRemaining;
    String  session5hReset;         // ISO 8601
    int     tokensRemaining;
    int     requestsRemaining;
};

UsageData fetchClaudeUsage();
```

### `src/display.h`

```cpp
#pragma once
#include <TFT_eSPI.h>
#include "claude_api.h"

void displaySplash(TFT_eSPI& tft);
void displayUsage(TFT_eSPI& tft, const UsageData& data);
void displayError(TFT_eSPI& tft, const String& msg);

// Draws a labelled progress bar
void drawBar(TFT_eSPI& tft, int x, int y, int w, int h,
             float pct, uint16_t color, const String& label);
```

---

## 14. Differences from Original Clawdmeter

| Aspect | Original Clawdmeter | This Project (CYD) |
|--------|--------------------|--------------------|
| MCU | ESP32-S3 | ESP32 (WROOM-32) |
| Display | 2.16" AMOLED 480×480 | 2.8" TFT ILI9341 240×320 |
| Touch | Capacitive (CST9220) | Resistive (XPT2046) |
| Transport | Bluetooth LE (BLE) | Wi-Fi (HTTPS direct) |
| Host daemon | Required (Python + `bleak`) | Not required |
| Framework | ESP-IDF + LVGL | Arduino + TFT_eSPI |
| Language | C (ESP-IDF) | C++ (Arduino) |
| Animations | Pixel-art "Clawd" sprite | Custom / user-defined |

The CYD version is simpler to set up — no daemon, no BLE pairing. The ESP32 calls the Claude API directly over Wi-Fi.

---

## 15. Troubleshooting

### Screen stays white / no display
- Check that `TFT_BL` (GPIO 21) is set `HIGH` before calling `tft.init()`.
- Verify `SPI_FREQUENCY` is not too high — try `40000000` first.

### Screen shows garbled colours
- `tft.setRotation()` value may need to be 0, 1, 2, or 3 — try each.
- Confirm `ILI9341_DRIVER` is the only driver defined (not ILI9486 etc.).

### Touch coordinates are inverted / wrong
- Run **Settings → Re-calibrate Touch** (or allow the automatic calibration on first WiFi connect) — this stores a direction-agnostic 2-point map in NVS.
- If calibration always shows "failed": check the serial monitor for `span_x` and `span_y` values. Both must be > 200 and > 100 respectively. If they are tiny, the ADC readings are not changing between taps — re-check the SPI wiring (see [Section 16](#16-touch-sensor--implementation-notes)).
- **Never call `_ts.begin()` with no argument on the CYD** — it uses the wrong default SPI pins. Always pass a `SPIClass(VSPI)` initialised with `begin(25, 39, 32, 33)`.

### COM port not detected on Windows
- Install CH340 driver: https://www.wch-ic.com/downloads/CH341SER_EXE.html
- Try a different USB cable (some are charge-only).

### Wi-Fi connects but HTTPS fails
- Use `WiFiClientSecure` with `client.setInsecure()` for quick testing (not for production).
- For proper TLS, load the Anthropic root CA certificate.

### API key rejected (401)
- Confirm the key starts with `sk-ant-`.
- Ensure `anthropic-version: 2023-06-01` header is present in every request.

---

## 16. Touch Sensor — Implementation Notes

### Critical: SPI Bus Initialisation

The XPT2046 on the CYD board is wired to **non-default VSPI pins**. Calling `ts.begin()` with no argument uses the global `SPI` object (default VSPI: SCK=18, MISO=19, MOSI=23) — which are the wrong GPIOs. The touch controller will silently return no readings.

**You must create a dedicated `SPIClass` and pass it to `begin()`:**

```cpp
#include <XPT2046_Touchscreen.h>
#include <SPI.h>

// CYD touch pins — non-default VSPI
static SPIClass            _touchSPI(VSPI);
static XPT2046_Touchscreen _ts(33, 36);   // CS=33, IRQ=36

void touch_init() {
    _touchSPI.begin(25, 39, 32, 33);  // SCK, MISO, MOSI, CS
    _ts.begin(_touchSPI);             // pass the correctly-pinned bus
    _ts.setRotation(1);               // pass-through, no transform
}
```

### CYD Touch Pin Mapping

| Signal | GPIO | Notes |
|--------|------|-------|
| SCK | 25 | |
| MISO | 39 | Input-only — do not drive |
| MOSI | 32 | |
| CS | 33 | |
| IRQ | 36 | Input-only — do not drive |

### Coordinate Axis Behaviour (rotation=1)

With `setRotation(1)` the library applies no transform, so `getPoint()` returns the raw ADC values directly:

| `p.x` (= `adc_x`) | Horizontal axis | **Decreases** left → right (~3800 left, ~200 right) |
|----|----|----|
| `p.y` (= `adc_y`) | Vertical axis | **Increases** top → bottom (~200 top, ~3800 bottom) |

The `toScreen()` mapping in `touch.cpp` accounts for this:

```cpp
// p.x (adc_x) is horizontal but inverted → mapped to screen X
// p.y (adc_y) is vertical and normal    → mapped to screen Y
sx = map(rawX, _calXMax, _calXMin, 0, 320);
sy = map(rawY, _calYMin, _calYMax, 0, 240);
```

> **Do not swap rawX and rawY** here — a previous bug did exactly that and caused swipes to register on the wrong axis.

---

## 17. Touch Calibration System

### Overview

The calibration system maps two known screen positions to the raw ADC values the XPT2046 reports when those positions are tapped. Linear interpolation then converts any raw reading to a screen coordinate — without assuming any particular axis direction or hardware variant.

### Calibration Points

| Point | Screen position | Purpose |
|-------|----------------|---------|
| A | (20, 20) — top-left area | Low-x, low-y reference |
| B | (299, 219) — bottom-right area | High-x, high-y reference |

### How It Works

```
toScreen(rawX, rawY):
    sx = 20 + (rawX - rx1) × 279 / (rx2 - rx1)
    sy = 20 + (rawY - ry1) × 199 / (ry2 - ry1)
```

`(rx1, ry1)` and `(rx2, ry2)` are the raw readings at points A and B respectively.
The formula handles any direction (increasing or decreasing) because the sign of the denominator is preserved.

### NVS Storage

Calibration data is saved to flash (NVS, namespace `"clawd"`) and survives reboots:

| Key | Type | Description |
|-----|------|-------------|
| `tcal_v` | uint8 | Version (currently `3`) — old data discarded on mismatch |
| `tcal` | bool | `true` = calibration has been saved |
| `tcal_r1x` | int32 | Raw `p.x` at screen (20, 20) |
| `tcal_r1y` | int32 | Raw `p.y` at screen (20, 20) |
| `tcal_r2x` | int32 | Raw `p.x` at screen (299, 219) |
| `tcal_r2y` | int32 | Raw `p.y` at screen (299, 219) |

Bumping `CAL_VERSION` in `touch.cpp` automatically invalidates all stored calibrations and forces a fresh calibration on next boot.

### Running Calibration

**Automatic (first time):** Calibration runs automatically the first time WiFi connects successfully, if no valid calibration exists in NVS.

**Manual re-run:** Open Settings (swipe down from top) → tap **Re-calibrate Touch**.

**UI flow:**

```
Step 1/2: Tap the crosshair ← top-left corner  →  green dot confirms tap
Step 2/2: Tap the crosshair ← bottom-right      →  green dot confirms tap
Result: "Calibration saved!" or "Calibration failed"
```

**Failure display:** If the two taps are less than 200 raw units apart on either axis (`abs(span) < threshold`), the screen shows the actual span values so you can diagnose the problem:

```
Calibration failed
span_x=45 span_y=12 (need >200, >100)
Using previous values
```

### Default Values (pre-calibration)

If no calibration exists, the system uses these defaults which provide a usable (approximate) mapping on most CYD boards:

```cpp
_rx1 = 3500, _ry1 = 300;   // assumed raw at screen (20,  20)
_rx2 = 300,  _ry2 = 3500;  // assumed raw at screen (299, 219)
```

---

## 18. UI Gestures & Navigation

The CYD's resistive touch panel supports three gesture types, all recognised in `touch_update()` and dispatched from `loop()`.

### Swipe Down — Open Settings

| Property | Value |
|----------|-------|
| Direction | Top edge → downward |
| Start zone | `sy < 60` px from top |
| Minimum travel | 60 px |
| Dominant axis | Vertical (`abs(dy) > abs(dx)`) |

Touch anywhere in the top 60 pixels and drag **downward at least 60 px** to open the Settings screen.

### Swipe Up — Close Settings

| Property | Value |
|----------|-------|
| Direction | Bottom edge → upward |
| Start zone | `sy > 180` px from top |
| Minimum travel | 60 px |
| Dominant axis | Vertical |

Touch anywhere below `y=180` and drag **upward at least 60 px** to close Settings and return to the dashboard.

### Tap — Button Selection

Any touch that moves less than 15 px in both axes is classified as a **tap**. Tap coordinates are used to hit-test buttons on the Settings screen and within confirmation dialogs.

### Zone Diagram (landscape 320×240)

```
┌──────────────────────────────────────────┐ y=0
│  ░░░░░ swipe-DOWN start zone ░░░░░░░░░░ │ y=0–60
│                                          │
│            (main dashboard)              │
│                                          │
│  ░░░░░ swipe-UP start zone ░░░░░░░░░░░░ │ y=180–239
└──────────────────────────────────────────┘ y=239
```

### Touch Constants (adjustable in `touch.h`)

```cpp
#define SWIPE_MIN_DIST   60    // minimum px travel to register a swipe
#define SWIPE_TOP_ZONE   60    // swipe-down must START above this y
#define SWIPE_BOT_ZONE  180    // swipe-up must START below this y
```

---

## 19. Settings Screen & Confirmation Dialogs

### Opening / Closing

| Action | Gesture |
|--------|---------|
| Open Settings | Swipe down from top edge |
| Close Settings | Swipe up from bottom edge |

### Available Actions

| Button | Action | Requires Confirm? |
|--------|--------|:-----------------:|
| WiFi: ON / OFF | Toggle WiFi connection | Yes (OFF only) |
| Reset WiFi Configuration | Erase SSID, password, JWT → return to setup portal | Yes |
| Re-calibrate Touch | Run 2-point calibration UI | No |
| Restart ClaudeMeter | Soft reboot (`ESP.restart()`) | Yes |

### Confirmation Dialog

Destructive actions show a blocking modal overlay before executing:

```
┌─────────────────────────────────────────┐
│           WiFi Off?                     │  ← title (font 4, white)
│─────────────────────────────────────────│
│       Disconnect from WiFi?             │  ← detail (font 1, dim)
│                                         │
│  ┌──────────────┐  ┌──────────────────┐ │
│  │   Cancel     │  │    Confirm       │ │  ← Cancel = grey, Confirm = red
│  └──────────────┘  └──────────────────┘ │
└─────────────────────────────────────────┘
```

- Tap **Confirm** → action executes
- Tap **Cancel** → returns to Settings, no action taken
- Tap **outside the dialog** → treated as Cancel

The dialog is implemented in `settingsScreen_confirm()` in `src/screens/settings_screen.cpp`. It runs a blocking `touch_update()` loop until a tap lands on one of the buttons.

### Settings Screen Layout

```
┌──────────────────────────────────────────┐
│  Settings            swipe ↑ to close   │ title bar
├──────────────────────────────────────────┤
│  WiFi: MyNetwork          IP: x.x.x.x   │ status row
├──────────────────────────────────────────┤
│  [● WiFi: ON  ]                         │ y≈58  toggle
│  [  Reset WiFi Configuration  ]         │ y≈96  danger (red)
│  [  Re-calibrate Touch        ]         │ y≈134 neutral
│  [  Restart ClaudeMeter       ]         │ y≈172 neutral
├──────────────────────────────────────────┤
│       Swipe UP from bottom to return    │ hint
└──────────────────────────────────────────┘
```

---

## 20. Credits & References

- **Clawdmeter** (original project): [github.com/HermannBjorgvin/Clawdmeter](https://github.com/HermannBjorgvin/Clawdmeter)
- **ESP32-2432S028 Pinout & Datasheet**: [mischianti.org](https://mischianti.org/esp32-2432s028-cheap-yellow-display-high-resolution-pinout-datasheet-schema-and-specs/)
- **CYD Getting Started (Random Nerd Tutorials)**: [randomnerdtutorials.com/cheap-yellow-display-esp32-2432s028r/](https://randomnerdtutorials.com/cheap-yellow-display-esp32-2432s028r/)
- **CYD Pinout (Random Nerd Tutorials)**: [randomnerdtutorials.com/esp32-cheap-yellow-display-cyd-pinout-esp32-2432s028r/](https://randomnerdtutorials.com/esp32-cheap-yellow-display-cyd-pinout-esp32-2432s028r/)
- **Community CYD repo**: [github.com/witnessmenow/ESP32-Cheap-Yellow-Display](https://github.com/witnessmenow/ESP32-Cheap-Yellow-Display)
- **TFT_eSPI library**: [github.com/Bodmer/TFT_eSPI](https://github.com/Bodmer/TFT_eSPI)
- **Anthropic Rate Limits API Docs**: [platform.claude.com/docs/en/api/rate-limits](https://platform.claude.com/docs/en/api/rate-limits)
- **CNX Software writeup on Clawdmeter**: [cnx-software.com](https://www.cnx-software.com/2026/05/14/clawdmeter-a-diy-esp32-s3-desk-dashboard-for-claude-code-token-usage-monitoring/)
