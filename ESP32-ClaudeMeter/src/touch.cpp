#include "touch.h"
#include "ui/colors.h"
#include <XPT2046_Touchscreen.h>
#include <SPI.h>
#include <Preferences.h>

// XPT2046 is on VSPI but with non-default CYD pins (not GPIO 18/19/23).
//   SCK=25  MISO=39(input-only)  MOSI=32  CS=33  IRQ=36(input-only)
static SPIClass            _touchSPI(VSPI);
static XPT2046_Touchscreen _ts(33, 36);  // CS=33, IRQ=36

// ── Calibration storage ───────────────────────────────────────────────
// Two reference points stored as raw (p.x, p.y) values at known screen positions.
// Interpolation is direction-agnostic: works regardless of which axis the ADC
// channels are wired to on any CYD variant.
//
// Point 1 (A): screen (CAL_X1, CAL_Y1) = (20, 20)
// Point 2 (B): screen (CAL_X2, CAL_Y2) = (299, 219)

#define CAL_X1  20
#define CAL_Y1  20
#define CAL_X2  299
#define CAL_Y2  219
#define CAL_DX  279   // CAL_X2 - CAL_X1
#define CAL_DY  199   // CAL_Y2 - CAL_Y1

// Bump when calibration format changes — old NVS data is discarded automatically
#define CAL_VERSION  3

// Defaults that give a usable (uncalibrated) mapping on most CYD boards.
// Replaced by actual measurements after running calibration.
static int _rx1 = 3500, _ry1 = 300;   // raw p.x, p.y at screen (20, 20)
static int _rx2 = 300,  _ry2 = 3500;  // raw p.x, p.y at screen (299, 219)

static void _calSave() {
    Preferences p;
    p.begin("clawd", false);
    p.putUChar("tcal_v",   CAL_VERSION);
    p.putBool ("tcal",     true);
    p.putInt  ("tcal_r1x", _rx1);
    p.putInt  ("tcal_r1y", _ry1);
    p.putInt  ("tcal_r2x", _rx2);
    p.putInt  ("tcal_r2y", _ry2);
    p.end();
}

static bool _calLoad() {
    Preferences p;
    p.begin("clawd", true);
    uint8_t ver = p.getUChar("tcal_v", 0);
    bool ok = (ver == CAL_VERSION) && p.getBool("tcal", false);
    if (ok) {
        _rx1 = p.getInt("tcal_r1x", 3500);
        _ry1 = p.getInt("tcal_r1y", 300);
        _rx2 = p.getInt("tcal_r2x", 300);
        _ry2 = p.getInt("tcal_r2y", 3500);
    }
    p.end();
    return ok;
}

// ── Coordinate mapping (direction-agnostic) ────────────────────────────
static void toScreen(int rawX, int rawY, int &sx, int &sy) {
    // Linear interpolation from the two calibration reference points.
    // Handles any axis direction or inversion automatically.
    const int dx = _rx2 - _rx1;
    const int dy = _ry2 - _ry1;
    sx = (dx != 0) ? (CAL_X1 + (rawX - _rx1) * CAL_DX / dx) : 160;
    sy = (dy != 0) ? (CAL_Y1 + (rawY - _ry1) * CAL_DY / dy) : 120;
    sx = constrain(sx, 0, 319);
    sy = constrain(sy, 0, 239);
}

// ── Gesture state ──────────────────────────────────────────────────────
static bool  _swipeDown = false;
static bool  _swipeUp   = false;
static bool  _tapped    = false;
static int   _tapX = 0, _tapY = 0;

static bool  _touching = false;
static int   _startX = 0, _startY = 0;
static int   _curX   = 0, _curY   = 0;

// ── Public API ────────────────────────────────────────────────────────
void touch_init() {
    _calLoad();
    _touchSPI.begin(25, 39, 32, 33);  // SCK, MISO, MOSI, CS
    _ts.begin(_touchSPI);
    _ts.setRotation(1);
}

void touch_update() {
    _swipeDown = false;
    _swipeUp   = false;
    _tapped    = false;

    bool isTouched = _ts.touched();

    if (isTouched) {
        TS_Point p = _ts.getPoint();
        int sx, sy;
        toScreen(p.x, p.y, sx, sy);
        _curX = sx; _curY = sy;

        if (!_touching) {
            _touching = true;
            _startX = sx; _startY = sy;
        }
    } else {
        if (_touching) {
            int dy = _curY - _startY;
            int dx = _curX - _startX;

            if (abs(dy) > SWIPE_MIN_DIST && abs(dy) > abs(dx)) {
                if (dy > 0 && _startY < SWIPE_TOP_ZONE)  _swipeDown = true;
                else if (dy < 0 && _startY > SWIPE_BOT_ZONE) _swipeUp = true;
            } else if (abs(dy) < 15 && abs(dx) < 15) {
                _tapped = true;
                _tapX = _curX; _tapY = _curY;
            }
            _touching = false;
        }
    }
}

bool touch_swipeDownDetected() { return _swipeDown; }
bool touch_swipeUpDetected()   { return _swipeUp;   }

bool touch_tappedAt(int &x, int &y) {
    if (!_tapped) return false;
    x = _tapX; y = _tapY;
    return true;
}

bool touch_getXY(int &x, int &y) {
    if (!_touching) return false;
    x = _curX; y = _curY;
    return true;
}

bool touch_isCalibrated() {
    Preferences p;
    p.begin("clawd", true);
    uint8_t ver = p.getUChar("tcal_v", 0);
    bool ok = (ver == CAL_VERSION) && p.getBool("tcal", false);
    p.end();
    return ok;
}

// ── Calibration UI ────────────────────────────────────────────────────
static void _drawCrosshair(TFT_eSPI &tft, int x, int y) {
    tft.drawFastHLine(x - 14, y,      29, C_TEXT_ACC);
    tft.drawFastVLine(x,      y - 14, 29, C_TEXT_ACC);
    tft.drawCircle(x, y, 10, C_TEXT_ACC);
    tft.drawCircle(x, y,  3, C_TEXT_ACC);
}

static void _waitRawTap(int &rawX, int &rawY) {
    while (_ts.touched()) delay(20);   // drain existing touch
    delay(80);
    while (!_ts.touched()) delay(20);  // wait for press
    delay(80);                          // debounce

    long sumX = 0, sumY = 0;
    int  n = 0;
    unsigned long t = millis();
    while (_ts.touched() && millis() - t < 800) {
        TS_Point p = _ts.getPoint();
        sumX += p.x; sumY += p.y;
        n++;
        delay(20);
    }
    rawX = (n > 0) ? (int)(sumX / n) : 2000;
    rawY = (n > 0) ? (int)(sumY / n) : 2000;
}

static void _calScreen(TFT_eSPI &tft, const char *step, int px, int py) {
    tft.fillScreen(C_BG);
    tft.setTextDatum(TC_DATUM);
    tft.setTextFont(4);
    tft.setTextColor(C_TEXT_W, C_BG);
    tft.drawString("Touch Calibration", 160, 8);

    tft.setTextFont(1);
    tft.setTextColor(C_TEXT_DIM, C_BG);
    tft.drawString(step, 160, 42);
    tft.drawString("Tap the crosshair precisely", 160, 54);

    _drawCrosshair(tft, px, py);
    tft.setTextDatum(TL_DATUM);
}

void touch_runCalibration(TFT_eSPI &tft) {
    // ── Point A — top-left (screen 20, 20) ───────────────────────────
    _calScreen(tft, "Step 1 / 2", CAL_X1, CAL_Y1);

    int rx1, ry1;
    _waitRawTap(rx1, ry1);
    tft.fillCircle(CAL_X1, CAL_Y1, 10, C_TEXT_OK);
    delay(400);

    // ── Point B — bottom-right (screen 299, 219) ──────────────────────
    _calScreen(tft, "Step 2 / 2", CAL_X2, CAL_Y2);

    int rx2, ry2;
    _waitRawTap(rx2, ry2);
    tft.fillCircle(CAL_X2, CAL_Y2, 10, C_TEXT_OK);
    delay(400);

    // ── Sanity check: spans must be large enough to be meaningful ─────
    // abs() is used deliberately — works for any axis direction/inversion.
    int span_x = abs(rx2 - rx1);
    int span_y = abs(ry2 - ry1);

    tft.fillScreen(C_BG);
    tft.setTextDatum(MC_DATUM);

    if (span_x > 200 && span_y > 100) {
        // Store the two reference points directly — no assumption about direction
        _rx1 = rx1; _ry1 = ry1;
        _rx2 = rx2; _ry2 = ry2;
        _calSave();

        tft.setTextFont(2);
        tft.setTextColor(C_TEXT_OK, C_BG);
        tft.drawString("Calibration saved!", 160, 110);
        tft.setTextFont(1);
        tft.setTextColor(C_TEXT_DIM, C_BG);
        tft.drawString("Continuing...", 160, 138);
    } else {
        tft.setTextFont(2);
        tft.setTextColor(C_TEXT_ERR, C_BG);
        tft.drawString("Calibration failed", 160, 100);
        tft.setTextFont(1);
        tft.setTextColor(C_TEXT_DIM, C_BG);
        char dbg[64];
        snprintf(dbg, sizeof(dbg), "span_x=%d span_y=%d (need >200, >100)", span_x, span_y);
        tft.drawString(dbg, 160, 125);
        tft.drawString("Using previous values", 160, 145);
    }
    tft.setTextDatum(TL_DATUM);
    delay(1500);
}
