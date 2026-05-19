# ESP32 CYD ClaudeMeter — Setup Guide

A Claude Code token-usage dashboard on the **ESP32-2432S028 ("Cheap Yellow Display")**.  
The ESP32 polls your local backend server every 60 s and renders live rate-limit bars.

---

## Prerequisites

| Tool | Where to get |
|------|-------------|
| Claude Code CLI | `npm i -g @anthropic-ai/claude-code` then `claude login` |
| Python 3.11+ **or** Docker | python.org / docker.com |
| VS Code + PlatformIO extension | marketplace.visualstudio.com |
| CH340 USB driver (Windows) | https://www.wch-ic.com/downloads/CH341SER_EXE.html |

Make sure you have logged in at least once so the credentials file exists:

```bash
ls ~/.claude/.credentials.json   # must exist
claude --version                  # e.g. 2.1.144 (Claude Code)
```

---

## Part 1 — Backend Server

### Option A: Docker (recommended)

```bash
cd esp32-CYD-ClaudeMeter/backend

# 1. Copy env template and fill in secrets
cp .env.example .env
nano .env        # set JWT_SECRET and DEVICE_REGISTER_TOKEN

# 2. Start
docker-compose up -d

# 3. Check logs
docker-compose logs -f
```

Expected startup output:
```
[startup] Reading credentials from /root/.claude/.credentials.json
[startup] Token loaded, expires_at_ms=...
INFO:     Uvicorn running on http://0.0.0.0:8080
```

### Option B: Direct (no Docker)

```bash
cd esp32-CYD-ClaudeMeter/backend

cp .env.example .env
nano .env        # set JWT_SECRET and DEVICE_REGISTER_TOKEN

python3 -m venv venv
source venv/bin/activate      # Windows: venv\Scripts\activate
pip install -r requirements.txt

uvicorn main:app --host 0.0.0.0 --port 8080
```

### Configure `.env`

```env
# Required — make up two random strings
JWT_SECRET=your-long-random-string-here
DEVICE_REGISTER_TOKEN=another-secret-token-here

# Optional (defaults shown)
# CLAUDE_CREDENTIALS=/root/.claude/.credentials.json
# CLAUDE_MODEL=claude-haiku-4-5-20251001
# CACHE_TTL=300
```

> **Docker note:** The `docker-compose.yml` mounts `~/.claude` read-only into the
> container. If your Claude Code is installed on **Windows** (not WSL), edit
> `docker-compose.yml` and uncomment the Windows path line:
> ```yaml
> # - /mnt/c/Users/YourName/.claude:/root/.claude:ro
> ```

---

## Part 2 — Test the Backend

### 1. Health check (no auth needed)

```bash
curl http://localhost:8080/api/health
```

Expected response:
```json
{"status": "ok", "has_token": true, "token_valid": true, ...}
```

If `token_valid` is false, re-run `claude` to refresh your login.

### 2. Get a JWT token

The `/api/usage` endpoint requires a Bearer token. Obtain one with the
`DEVICE_REGISTER_TOKEN` from your `.env`:

```bash
curl -s -X POST http://localhost:8080/api/devices/register \
  -H "Content-Type: application/json" \
  -d '{"register_token":"YOUR_DEVICE_REGISTER_TOKEN","device_id":"test"}'
```

Response:
```json
{"token": "eyJ...", "device_id": "test"}
```

### 3. Test usage endpoint

```bash
curl http://localhost:8080/api/usage \
  -H "Authorization: Bearer eyJ..."
```

Expected response:
```json
{
  "session_5h": {"utilization": 0.12, "remaining": 88000, "resets_in_minutes": 234},
  "weekly":     {"utilization": 0.05, "remaining": 950000, "resets_in_days": 6},
  "claude_status": "Idle",
  ...
}
```

### Note your server's LAN IP

The ESP32 will connect to this IP:

```bash
hostname -I | awk '{print $1}'
# example: 192.168.1.50
```

---

## Part 3 — ESP32 Firmware

### 1. Create `secrets.h` (required, gitignored)

In VS Code, create the file `ESP32-ClaudeMeter/include/secrets.h`:

```cpp
#pragma once
// Fill these in — never commit this file
#define WIFI_SSID      "your_wifi_name"
#define WIFI_PASSWORD  "your_wifi_password"
```

> The WiFi credentials stored here are only used as a fallback. The main
> credentials come from the captive-portal setup screen.

### 2. Flash firmware

In VS Code with PlatformIO installed:

1. Open the `ESP32-ClaudeMeter/` folder
2. Click the **Upload** button (→ arrow) in the bottom toolbar  
   *Or via terminal:*
   ```bash
   cd ESP32-ClaudeMeter
   pio run --target upload
   ```

### 3. Open serial monitor

```bash
pio device monitor   # 115200 baud
```

Watch for boot messages to confirm the firmware is running.

---

## Part 4 — First-Time WiFi Setup

### Step 1: First boot

On power-up, the display shows a QR code and the text **"ClaudeMeter-Setup"**.

### Step 2: Connect your phone

1. Open phone **WiFi settings** → connect to **`ClaudeMeter-Setup`**
2. A browser page opens automatically (or navigate to **`http://192.168.4.1`**)

### Step 3: Fill in the form

| Field | Value |
|-------|-------|
| WiFi Network | Your home WiFi SSID (auto-scanned) |
| WiFi Password | Your WiFi password |
| Backend URL | `http://192.168.1.50:8080` ← your server LAN IP |
| Register Token | The `DEVICE_REGISTER_TOKEN` value from your `.env` |

Tap **Save & Connect**.

### Step 4: ESP32 restarts

The device:
1. Connects to WiFi
2. Runs **touch calibration** (tap two crosshairs on screen — one-time only)
3. Registers with the backend → receives JWT
4. Shows the main dashboard

---

## Part 5 — What You See

### Main screen

```
┌──────────────────────────────────────────────────┐
│  [Clawd sprite]  5h Usage  ████░░░░░░  12%       │
│                            2h 34m left           │
│                  Weekly    ██░░░░░░░░   5%       │
│                            6d 11h left           │
├──────────────────────────────────────────────────┤
│ ● Idle                              14:23        │
└──────────────────────────────────────────────────┘
```

**Clawd sprite moods:**

| Mood | Usage | Animation |
|------|-------|-----------|
| Idle | 0–30% | Breathing creature |
| Working | 30–60% | Typing at laptop |
| Busy | 60–85% | DJing at turntable |
| Exhausted | 85–100% | Sleeping with Z's |

### Touch gestures

| Gesture | Action |
|---------|--------|
| Swipe top → bottom | Open settings |
| Swipe bottom → top | Close settings |

---

## Part 6 — Settings Screen

Swipe down from the top edge to open settings.

| Button | Action |
|--------|--------|
| WiFi: ON / OFF | Toggle WiFi connection |
| Reset WiFi Configuration | Wipe credentials → returns to setup portal |
| Re-calibrate Touch | Run the 2-point touch calibration again |
| Restart ClaudeMeter | Soft reboot |

Swipe up from the bottom edge to return to the dashboard.

### Touch Calibration

Calibration runs automatically the **first time** WiFi connects.  
It can be re-run any time via **Settings → Re-calibrate Touch**.

Two crosshairs appear one at a time — tap each precisely. The calibration
values are saved to flash (NVS) and survive power cycles.

---

## Part 7 — Keep the Backend Running

### Docker (auto-restart already configured)

```bash
docker-compose up -d       # starts in background, restarts on reboot
docker-compose logs -f     # watch logs
docker-compose down        # stop
```

### Systemd service (direct/non-Docker)

```bash
sudo nano /etc/systemd/system/claudemeter.service
```

```ini
[Unit]
Description=ClaudeMeter Backend
After=network.target

[Service]
User=YOUR_USERNAME
WorkingDirectory=/home/YOUR_USERNAME/esp32-CYD-ClaudeMeter/backend
EnvironmentFile=/home/YOUR_USERNAME/esp32-CYD-ClaudeMeter/backend/.env
ExecStart=/home/YOUR_USERNAME/esp32-CYD-ClaudeMeter/backend/venv/bin/uvicorn \
    main:app --host 0.0.0.0 --port 8080
Restart=on-failure
RestartSec=5

[Install]
WantedBy=multi-user.target
```

```bash
sudo systemctl daemon-reload
sudo systemctl enable claudemeter
sudo systemctl start claudemeter
sudo systemctl status claudemeter
```

---

## Troubleshooting

### `{"detail": "Not authenticated"}`
You hit `/api/usage` without a Bearer token. See **Part 2 → Get a JWT token** to obtain one for testing.

### Backend logs `WARNING: Invalid HTTP request received`
The ESP32 is sending a TLS handshake to a plain-HTTP backend. Fix: make sure the Backend URL you entered in the setup portal starts with **`http://`** (not `https://`).

### Backend logs `[token] Read-only credentials mount — refreshed in memory only`
Normal behaviour for Docker with `:ro` credentials mount. The token is refreshed in memory; no action needed. If the process restarts, it re-reads the latest token from disk.

### `{"status": "warn", "token_valid": false}` from `/api/health`
The OAuth token has expired. Run `claude` once in a terminal to trigger a fresh login/refresh, then restart the backend (or wait — the backend will auto-refresh on the next API call).

### Screen blank / white
- Confirm GPIO 21 (backlight) is `HIGH` before `tft.init()`
- Try lowering `SPI_FREQUENCY` to `40000000` in `platformio.ini`

### Touch coordinates wrong after calibration fails
Go to **Settings → Re-calibrate Touch** and tap both crosshairs precisely.

### ESP32 stuck on "Connecting to WiFi..."
- Check SSID/password were entered correctly in the portal
- Long-press the **Reset** button (EN) to force restart
- If still failing: Settings → Reset WiFi Configuration → re-enter credentials

### COM port not found on Windows
Install the CH340 driver: https://www.wch-ic.com/downloads/CH341SER_EXE.html  
Use a data-capable USB cable (not charge-only).
