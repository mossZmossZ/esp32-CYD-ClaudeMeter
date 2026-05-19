#include "settings_screen.h"
#include "../ui/colors.h"
#include "../storage.h"
#include "../config.h"
#include "../touch.h"
#include <WiFi.h>

extern TFT_eSPI tft;

// ── Layout ────────────────────────────────────────────────────────────
//
//  ┌─────────────────────────────────────────┐
//  │  ⚙ Settings          [swipe ↑ to close] │  y=0-26
//  ├─────────────────────────────────────────┤
//  │  WiFi: MyNetwork       IP: 192.168.1.x  │  y=32-50
//  ├─────────────────────────────────────────┤
//  │  [●  WiFi: ON  ]   toggle               │  y=60-98
//  │  [   Reset WiFi Config  ]               │  y=108-146
//  │  [   Restart ClaudeMeter]               │  y=156-194
//  ├─────────────────────────────────────────┤
//  │  ↑ swipe up to return                   │  y=226-240
//  └─────────────────────────────────────────┘

#define BTN_X    20
#define BTN_W   280
#define BTN_H    36
#define BTN_R     8

#define BTN_Y_WIFI      58
#define BTN_Y_RESET     96
#define BTN_Y_CALIBRATE 134
#define BTN_Y_RESTART   172

static void drawToggleBtn(int y, bool on) {
    uint16_t bg  = on ? 0x0760 : 0x2945;    // green : dark grey
    uint16_t dot = on ? C_TEXT_OK : C_TEXT_DIM;
    tft.fillRoundRect(BTN_X, y, BTN_W, BTN_H, BTN_R, bg);
    tft.drawRoundRect(BTN_X, y, BTN_W, BTN_H, BTN_R, C_BORDER);
    tft.fillCircle(BTN_X + 18, y + BTN_H / 2, 8, dot);
    tft.setTextFont(2);
    tft.setTextColor(C_TEXT_W, bg);
    tft.setTextDatum(ML_DATUM);
    tft.drawString(on ? "WiFi: ON" : "WiFi: OFF", BTN_X + 34, y + BTN_H / 2);
    tft.setTextDatum(TL_DATUM);
}

static void drawActionBtn(int y, const char *label, uint16_t bg) {
    tft.fillRoundRect(BTN_X, y, BTN_W, BTN_H, BTN_R, bg);
    tft.drawRoundRect(BTN_X, y, BTN_W, BTN_H, BTN_R, C_BORDER);
    tft.setTextFont(2);
    tft.setTextColor(C_TEXT_W, bg);
    tft.setTextDatum(MC_DATUM);
    tft.drawString(label, BTN_X + BTN_W / 2, y + BTN_H / 2);
    tft.setTextDatum(TL_DATUM);
}

void settingsScreen_draw(TFT_eSPI &t) {
    t.fillScreen(C_BG);

    // ── Title ─────────────────────────────────────────────────────────
    t.setTextFont(4);
    t.setTextColor(C_TEXT_W, C_BG);
    t.setTextDatum(TL_DATUM);
    t.drawString("Settings", 10, 3);

    // Swipe hint top-right
    t.setTextFont(1);
    t.setTextColor(C_TEXT_DIM, C_BG);
    t.setTextDatum(TR_DATUM);
    t.drawString("swipe up to close", 314, 8);
    t.setTextDatum(TL_DATUM);

    t.drawFastHLine(0, 27, 320, C_BORDER);

    // ── Status row ────────────────────────────────────────────────────
    String ssid = storage_getSSID();
    t.setTextFont(1);
    t.setTextColor(C_TEXT_DIM, C_BG);
    t.drawString("WiFi: " + (ssid.isEmpty() ? "Not set" : ssid), 10, 34);

    IPAddress ip = WiFi.localIP();
    if (ip[0]) {
        char buf[22];
        snprintf(buf, sizeof(buf), "IP: %d.%d.%d.%d", ip[0], ip[1], ip[2], ip[3]);
        t.setTextColor(C_TEXT_ACC, C_BG);
        t.setTextDatum(TR_DATUM);
        t.drawString(buf, 314, 34);
        t.setTextDatum(TL_DATUM);
    }

    t.drawFastHLine(0, 52, 320, C_BORDER);

    // ── Buttons ───────────────────────────────────────────────────────
    bool wifiOn = (WiFi.status() == WL_CONNECTED);
    drawToggleBtn(BTN_Y_WIFI, wifiOn);
    drawActionBtn(BTN_Y_RESET,      "Reset WiFi Configuration", 0x9000);
    drawActionBtn(BTN_Y_CALIBRATE,  "Re-calibrate Touch",       0x2945);
    drawActionBtn(BTN_Y_RESTART,    "Restart ClaudeMeter",      0x2945);

    // ── Bottom hint ───────────────────────────────────────────────────
    t.drawFastHLine(0, 212, 320, C_BORDER);
    t.setTextFont(1);
    t.setTextColor(C_TEXT_DIM, C_BG);
    t.setTextDatum(BC_DATUM);
    t.drawString("Swipe UP from bottom to return to dashboard", 160, 239);
    t.setTextDatum(TL_DATUM);
}

bool settingsScreen_confirm(TFT_eSPI &t, const char *title, const char *detail) {
    // ── Dark overlay ──────────────────────────────────────────────────
    t.fillRect(0, 0, 320, 240, 0x0821);

    // ── Dialog box ────────────────────────────────────────────────────
    const int DX = 20, DY = 52, DW = 280, DH = 136;
    t.fillRoundRect(DX, DY, DW, DH, 10, C_BG);
    t.drawRoundRect(DX, DY, DW, DH, 10, C_BORDER);

    t.setTextDatum(TC_DATUM);
    t.setTextFont(4);
    t.setTextColor(C_TEXT_W, C_BG);
    t.drawString(title, DX + DW / 2, DY + 10);

    t.drawFastHLine(DX + 10, DY + 46, DW - 20, C_BORDER);

    t.setTextFont(1);
    t.setTextColor(C_TEXT_DIM, C_BG);
    t.drawString(detail, DX + DW / 2, DY + 58);

    // ── Buttons ───────────────────────────────────────────────────────
    const int BY = DY + DH - 46;
    const int BH = 36, BW = 112;
    const int CANCEL_X  = DX + 14;
    const int CONFIRM_X = DX + DW - 14 - BW;

    t.fillRoundRect(CANCEL_X,  BY, BW, BH, 7, 0x2945);
    t.drawRoundRect(CANCEL_X,  BY, BW, BH, 7, C_BORDER);
    t.setTextFont(2);
    t.setTextColor(C_TEXT_W, 0x2945);
    t.drawString("Cancel", CANCEL_X + BW / 2, BY + BH / 2);

    t.fillRoundRect(CONFIRM_X, BY, BW, BH, 7, 0xA000);
    t.drawRoundRect(CONFIRM_X, BY, BW, BH, 7, C_BORDER);
    t.setTextColor(C_TEXT_W, 0xA000);
    t.drawString("Confirm", CONFIRM_X + BW / 2, BY + BH / 2);

    t.setTextDatum(TL_DATUM);

    // ── Wait for tap ──────────────────────────────────────────────────
    for (;;) {
        touch_update();
        int tx, ty;
        if (touch_tappedAt(tx, ty)) {
            if (tx >= CANCEL_X  && tx <= CANCEL_X  + BW && ty >= BY && ty <= BY + BH)
                return false;
            if (tx >= CONFIRM_X && tx <= CONFIRM_X + BW && ty >= BY && ty <= BY + BH)
                return true;
            // Tap outside dialog = cancel
            if (tx < DX || tx > DX + DW || ty < DY || ty > DY + DH)
                return false;
        }
        delay(10);
    }
}

SettingsAction settingsScreen_handleTap(int tx, int ty) {
    if (tx < BTN_X || tx > BTN_X + BTN_W) return SA_NONE;

    if (ty >= BTN_Y_WIFI      && ty <= BTN_Y_WIFI      + BTN_H) return SA_WIFI_TOGGLE;
    if (ty >= BTN_Y_RESET     && ty <= BTN_Y_RESET     + BTN_H) return SA_RESET_WIFI;
    if (ty >= BTN_Y_CALIBRATE && ty <= BTN_Y_CALIBRATE + BTN_H) return SA_CALIBRATE;
    if (ty >= BTN_Y_RESTART   && ty <= BTN_Y_RESTART   + BTN_H) return SA_RESTART;

    return SA_NONE;
}
