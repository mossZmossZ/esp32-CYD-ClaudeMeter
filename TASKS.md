# ESP32 CYD ClaudeMeter — Pending Tasks

## NEXT SESSION — Priority 1

*(No priority-1 tasks remaining — all complete)*

---

## Completed

### Session — UI Polish & Touch Fixes
- [x] **Animation slowed** — `mainScreen_tick()` now uses per-frame hold times (`FRAME_HOLD[]={1800,450}` ms) instead of the old equal 125 ms toggle; float amplitude reduced to ±2 px with ~15.7 s period
- [x] **Settings confirmation dialogs** — `settingsScreen_confirm()` shows a blocking modal (dark overlay + title + detail + Cancel/Confirm buttons) before WiFi-off, Reset Config, and Restart; non-destructive actions (WiFi-on, Re-calibrate) skip it
- [x] **Touch calibration redesigned (CAL_VERSION=3)** — replaced sign-dependent span math with direction-agnostic linear interpolation: stores raw `(rx1,ry1)` and `(rx2,ry2)` at two known screen positions, `toScreen()` interpolates without assuming axis direction; sanity check uses `abs()` so it passes for any CYD variant; shows debug span values on failure screen
- [x] **"Claude Meter..." animated brand label** — added between weekly block and status bar in `mainScreen_tick()`; "Claude" drawn in `C_BODY_IDLE` orange (right-aligned at panel centre), " Meter..." drawn in dim grey (left-aligned at same x); dot cycles every 500 ms through `""` → `"."` → `".."` → `"..."`, redraws only when phase changes

### Session — Backend & API
- [x] Real claudepix sprites: idle_breathe / work_coding / dance_djmix / expression_sleep — palette extended to 12 colours in `src/ui/clawd_sprites.h`
- [x] Touch calibration UI — runs once after first WiFi connect; re-triggerable from Settings → "Re-calibrate Touch"; saves to NVS in `touch.cpp`
- [x] Backend HTTP/HTTPS fix — `backend_client.cpp` now auto-selects `WiFiClient` vs `WiFiClientSecure` based on URL scheme, fixing "Invalid HTTP request received" from uvicorn
- [x] Backend token refresh bug fixed — `_refresh_token()` in `main.py` now updates in-memory cache BEFORE writing to disk, so Docker read-only credential mounts no longer break token refresh
- [x] Port discrepancy fixed — `main.py` docstring corrected from 8000 → 8080 to match Docker/Dockerfile
- [x] `step.md` rewritten as full Markdown setup guide: prerequisites, Docker + direct setup, how to get a JWT for testing, ESP32 flash, captive portal, touch calibration, settings, systemd service, troubleshooting

### Session — Touch Hardware Fixes
- [x] Touch sensor SPI bus fixed — `_ts.begin()` was using the global `SPI` object (default VSPI GPIO 18/19/23); now uses a dedicated `SPIClass(VSPI)` initialised with the actual CYD pins SCK=25 MISO=39 MOSI=32 CS=33 via `_touchSPI.begin(25,39,32,33)` then `_ts.begin(_touchSPI)`
- [x] Touch axis mapping fixed — CYD XPT2046 adc_x is horizontal (inverted) and adc_y is vertical; `toScreen()` was mapping them swapped (rawY→sx, rawX→sy), causing swipes to register in the wrong axis. Fixed to rawX→sx, rawY→sy
- [x] Touch calibration fixed — span signs were wrong (assumed rawY decreases left→right, rawX increases top→bottom; reality is opposite). Corrected to `span_x = rx1-rx2`, `span_y = ry2-ry1`. Clamp widened to [-500,4600] for valid extrapolation. CAL_VERSION=2 added to invalidate old stale NVS data

### Session — Core Build
- [x] Hello screen with 8-bit Claude logo, typewriter animation, backlight pulse
- [x] Hello screen with 8-bit Claude logo, typewriter animation, backlight pulse
- [x] Full project architecture: WiFi → FastAPI backend → ESP32
- [x] FastAPI backend with Claude Code OAuth token (`~/.claude/.credentials.json`)
- [x] Docker + docker-compose for backend on port 8080
- [x] 4-mood Clawd pixel art sprites (hand-crafted, 20×20)
- [x] Main screen: Clawd animation + 5h/weekly progress bars + status bar
- [x] Settings screen: WiFi toggle / Reset WiFi config / Restart
- [x] Setup screen: AP mode + QR code + captive portal HTML form
- [x] NTP time sync GMT+7 from time.google.com
- [x] RGB LED changes colour based on usage (green → yellow → red)
- [x] Touch swipe top→bottom opens settings, swipe bottom→up closes
- [x] JWT device authentication between ESP32 and backend
- [x] Fixed setup screen text overflow (was cut off at 2-3 words)
- [x] Backend caching (5 min) to avoid hitting Claude rate limits

## Known Issues / Future Work

- [x] Touch calibration — fully replaced by runtime 2-point calibration in `touch.cpp`;
      `TOUCH_X_MIN/MAX` / `TOUCH_Y_MIN/MAX` macros removed, NVS stores reference points directly
- [ ] Backend OAuth token refresh endpoint (`claude.ai/api/auth/oauth/token`)
      needs verification — may need updating if Anthropic changes the URL.
      Workaround: re-run `claude` to refresh the token manually; backend picks it up on next poll.
- [ ] OTA firmware update (deferred — add after dev phase is stable)
- [ ] Claude Code hooks to push live status to `/api/status`
      e.g. hook that POSTs `{"message":"Thinking"}` when Claude Code is active
