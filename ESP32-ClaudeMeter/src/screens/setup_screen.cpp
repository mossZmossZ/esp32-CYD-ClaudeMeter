#include "setup_screen.h"
#include "../ui/colors.h"
#include "../storage.h"
#include "../backend_client.h"
#include <WiFi.h>
#include <Preferences.h>
#include <WebServer.h>
#include <DNSServer.h>
#include "qrcode.h"

extern TFT_eSPI tft;

static const char AP_SSID[] = "ClaudeMeter-Setup";
static const uint8_t DNS_PORT = 53;

// ── QR code — scale 3 so it fits on the left panel (75×75 px) ─────────
static void drawQR(const char *text, int cx, int cy) {
    QRCode qr;
    uint8_t buf[qrcode_getBufferSize(2)];
    qrcode_initText(&qr, buf, 2, 0, text);

    const int scale = 3;                     // 25 modules × 3 = 75 px
    int totalPx = qr.size * scale;
    int ox = cx - totalPx / 2;
    int oy = cy - totalPx / 2;

    tft.fillRect(ox - 4, oy - 4, totalPx + 8, totalPx + 8, TFT_WHITE);

    for (uint8_t row = 0; row < qr.size; row++) {
        for (uint8_t col = 0; col < qr.size; col++) {
            uint16_t c = qrcode_getModule(&qr, col, row) ? TFT_BLACK : TFT_WHITE;
            tft.fillRect(ox + col * scale, oy + row * scale, scale, scale, c);
        }
    }
}

// ── Setup screen layout (320×240 landscape) ────────────────────────────
//
//  ┌──────────────────────────────────────┐
//  │  ⊙ WiFi Setup                        │ y=0-22
//  ├──────────────────────────────────────┤
//  │          │  Connect phone to WiFi:   │
//  │  [QR 75] │  ClaudeMeter-Setup        │
//  │  x=46    │                           │
//  │  y=120   │  Scan QR or open:         │
//  │          │  http://192.168.4.1       │
//  ├──────────────────────────────────────┤
//  │  Waiting for configuration...        │ y=228
//  └──────────────────────────────────────┘
//
// Right panel starts at x=98. Font 1 = ~6px/char → 36 chars fit easily.

static void drawSetupScreen() {
    tft.fillScreen(C_BG);

    // ── Title bar ─────────────────────────────────────────────────────
    tft.setTextFont(4);
    tft.setTextColor(C_TEXT_W, C_BG);
    tft.setTextDatum(TL_DATUM);
    tft.drawString("WiFi Setup", 10, 3);
    tft.drawFastHLine(0, 26, 320, C_BORDER);

    // ── Vertical divider ──────────────────────────────────────────────
    tft.drawFastVLine(91, 26, 200, C_BORDER);

    // ── QR code centred at (45, 120) ──────────────────────────────────
    drawQR("http://192.168.4.1", 45, 130);

    // ── Instructions (right panel x=98) ──────────────────────────────
    const int TX = 98;

    tft.setTextSize(1);
    tft.setTextDatum(TL_DATUM);

    tft.setTextFont(1);
    tft.setTextColor(C_TEXT_ACC, C_BG);
    tft.drawString("1. Connect phone to WiFi:", TX, 35);

    tft.setTextFont(2);
    tft.setTextColor(C_TEXT_W, C_BG);
    tft.drawString(AP_SSID, TX, 52);          // "ClaudeMeter-Setup" ~17 chars

    tft.drawFastHLine(TX, 78, 218, C_BORDER);

    tft.setTextFont(1);
    tft.setTextColor(C_TEXT_ACC, C_BG);
    tft.drawString("2. Scan QR or open:", TX, 85);

    tft.setTextFont(2);
    tft.setTextColor(C_TEXT_W, C_BG);
    tft.drawString("192.168.4.1", TX, 102);

    tft.setTextFont(1);
    tft.setTextColor(C_TEXT_DIM, C_BG);
    tft.drawString("3. Fill form & tap Save", TX, 128);

    // ── Bottom status ─────────────────────────────────────────────────
    tft.drawFastHLine(0, 224, 320, C_BORDER);
    tft.setTextFont(1);
    tft.setTextColor(C_TEXT_DIM, C_BG);
    tft.setTextDatum(BC_DATUM);
    tft.drawString("Waiting for configuration...", 160, 238);
    tft.setTextDatum(TL_DATUM);
}

// ── Captive portal HTML ───────────────────────────────────────────────
static const char SETUP_HTML[] PROGMEM = R"(<!DOCTYPE html>
<html><head><meta charset='utf-8'>
<meta name='viewport' content='width=device-width,initial-scale=1'>
<title>ClaudeMeter Setup</title>
<style>
  body{font-family:sans-serif;background:#0c0e1c;color:#fff;max-width:420px;margin:20px auto;padding:16px}
  h2{color:#ffbf47;margin-bottom:4px}
  p.sub{color:#aaa;font-size:13px;margin:0 0 16px}
  label{display:block;margin:14px 0 4px;color:#aaa;font-size:14px}
  input,select{width:100%;padding:10px;border-radius:6px;border:1px solid #444;
    background:#1a1f2e;color:#fff;box-sizing:border-box;font-size:15px}
  button{width:100%;padding:14px;margin-top:22px;background:#ffbf47;
    color:#000;border:none;border-radius:8px;font-size:16px;font-weight:bold;cursor:pointer}
  button:active{opacity:0.8}
  .note{font-size:12px;color:#555;margin-top:10px;text-align:center}
</style></head>
<body>
<h2>ClaudeMeter Setup</h2>
<p class='sub'>Configure WiFi &amp; backend connection</p>
<form action='/save' method='POST'>
  <label>WiFi Network</label>
  <select name='ssid'>%NETWORKS%</select>
  <label>WiFi Password</label>
  <input type='password' name='pass' placeholder='Leave empty if open network'>
  <label>Backend URL</label>
  <input type='text' name='backend' placeholder='http://192.168.x.x:8080'>
  <label>Register Token</label>
  <input type='text' name='regtoken' placeholder='DEVICE_REGISTER_TOKEN from .env'>
  <button type='submit'>Save &amp; Connect</button>
</form>
<p class='note'>ESP32 will restart and connect automatically.</p>
</body></html>)";

static const char SAVED_HTML[] PROGMEM = R"(<!DOCTYPE html>
<html><head><meta charset='utf-8'><title>Saved</title>
<style>body{font-family:sans-serif;background:#0c0e1c;color:#fff;
text-align:center;padding:60px 20px}
h2{color:#00c040;font-size:28px}p{color:#aaa}</style></head>
<body><h2>&#10003; Saved!</h2>
<p>ESP32 is restarting and connecting to WiFi...</p>
<p style='color:#ffbf47;margin-top:30px'>You can close this page.</p>
</body></html>)";

// ── Portal server ─────────────────────────────────────────────────────
static WebServer  _server(80);
static DNSServer  _dns;
static bool       _done = false;

static void handleRoot() {
    int n = WiFi.scanNetworks();
    String opts = "";
    for (int i = 0; i < n; i++) {
        opts += "<option value='" + WiFi.SSID(i) + "'>" + WiFi.SSID(i) + "</option>";
    }
    String page = FPSTR(SETUP_HTML);
    page.replace("%NETWORKS%", opts);
    _server.send(200, "text/html", page);
}

static void handleSave() {
    String ssid     = _server.arg("ssid");
    String pass     = _server.arg("pass");
    String backend  = _server.arg("backend");
    String regToken = _server.arg("regtoken");

    if (ssid.length() == 0 || backend.length() == 0) {
        _server.send(400, "text/plain", "Missing ssid or backend URL");
        return;
    }

    storage_saveWifi(ssid, pass);
    storage_saveBackend(backend);
    storage_saveJWT("");  // clear JWT — main.cpp will re-register on next boot

    {
        Preferences p;
        p.begin("clawd", false);
        p.putString("regtoken", regToken);
        p.end();
    }

    _server.send(200, "text/html", FPSTR(SAVED_HTML));
    delay(500);
    _done = true;
}

static void handleNotFound() {
    _server.sendHeader("Location", "http://192.168.4.1", true);
    _server.send(302, "text/plain", "");
}

void setupScreen_run(TFT_eSPI &t) {
    WiFi.mode(WIFI_AP);
    WiFi.softAP(AP_SSID);
    delay(200);

    _dns.start(DNS_PORT, "*", WiFi.softAPIP());
    _server.on("/",     HTTP_GET,  handleRoot);
    _server.on("/save", HTTP_POST, handleSave);
    _server.onNotFound(handleNotFound);
    _server.begin();

    drawSetupScreen();
    Serial.printf("[Setup] AP: %s  IP: %s\n", AP_SSID, WiFi.softAPIP().toString().c_str());

    while (!_done) {
        _dns.processNextRequest();
        _server.handleClient();
        delay(5);
    }

    _server.stop();
    _dns.stop();

    tft.fillScreen(C_BG);
    tft.setTextFont(4);
    tft.setTextColor(C_TEXT_OK, C_BG);
    tft.setTextDatum(MC_DATUM);
    tft.drawString("Saved! Restarting...", 160, 120);
    delay(1500);
    ESP.restart();
}
