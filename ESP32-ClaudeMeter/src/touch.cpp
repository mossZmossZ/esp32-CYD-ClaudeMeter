#include "touch.h"
#include "ui/colors.h"
#include <XPT2046_Touchscreen.h>
#include <SPI.h>
#include <Preferences.h>

// XPT2046 is on VSPI but with non-default CYD pins (not GPIO 18/19/23).
// Must create a separate SPIClass and pass it to begin() — the global SPI
// object uses the wrong pins and will never read a valid touch.
//   SCK=25  MISO=39(input-only)  MOSI=32  CS=33  IRQ=36(input-only)
static SPIClass            _touchSPI(VSPI);
static XPT2046_Touchscreen _ts(33, 36);  // CS=33, IRQ=36

// Runtime calibration — loaded from NVS or defaults on init.
//
// On the CYD board (rotation=1, no library transform):
//   p.x = adc_x → horizontal axis, DECREASES left→right (~3800 left, ~200 right)
//   p.y = adc_y → vertical   axis, INCREASES top→bottom (~200 top,  ~3800 bottom)
//
// toScreen(): sx = map(rawX=p.x, _calXMax, _calXMin, 0, 320)
//             sy = map(rawY=p.y, _calYMin, _calYMax, 0, 240)
static int _calXMin = 200,  _calXMax = 3800;  // p.x at right / left edge
static int _calYMin = 200,  _calYMax = 3800;  // p.y at top  / bottom edge

static bool  _swipeDown   = false;
static bool  _swipeUp     = false;
static bool  _tapped      = false;
static int   _tapX = 0, _tapY = 0;

static bool  _touching    = false;
static int   _startX = 0, _startY = 0;
static int   _curX   = 0, _curY   = 0;

// ── NVS helpers ───────────────────────────────────────────────────────
// Bump this when the axis mapping changes so stale NVS calibration is discarded.
#define CAL_VERSION 2

static void _calSave() {
    Preferences p;
    p.begin("clawd", false);
    p.putUChar("tcal_v",  CAL_VERSION);
    p.putBool ("tcal",    true);
    p.putInt  ("tcal_xn", _calXMin);
    p.putInt  ("tcal_xx", _calXMax);
    p.putInt  ("tcal_yn", _calYMin);
    p.putInt  ("tcal_yx", _calYMax);
    p.end();
}

static bool _calLoad() {
    Preferences p;
    p.begin("clawd", true);
    uint8_t ver = p.getUChar("tcal_v", 0);
    bool ok = (ver == CAL_VERSION) && p.getBool("tcal", false);
    if (ok) {
        _calXMin = p.getInt("tcal_xn", 200);
        _calXMax = p.getInt("tcal_xx", 3800);
        _calYMin = p.getInt("tcal_yn", 200);
        _calYMax = p.getInt("tcal_yx", 3800);
    }
    p.end();
    return ok;
}

// ── Coordinate mapping ────────────────────────────────────────────────
static void toScreen(int rawX, int rawY, int &sx, int &sy) {
    // rawX = p.x = adc_x (horizontal, inverted) → screen X
    // rawY = p.y = adc_y (vertical, normal)     → screen Y
    sx = map(rawX, _calXMax, _calXMin, 0, 320);
    sy = map(rawY, _calYMin, _calYMax, 0, 240);
    sx = constrain(sx, 0, 319);
    sy = constrain(sy, 0, 239);
}

// ── Public API ────────────────────────────────────────────────────────
void touch_init() {
    _calLoad();   // use saved calibration if available
    // Initialize VSPI on the actual CYD touch pins before handing it to the library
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
                if (dy > 0 && _startY < SWIPE_TOP_ZONE) {
                    _swipeDown = true;
                } else if (dy < 0 && _startY > SWIPE_BOT_ZONE) {
                    _swipeUp = true;
                }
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
    tft.drawFastHLine(x - 12, y,      25, C_TEXT_ACC);
    tft.drawFastVLine(x,      y - 12, 25, C_TEXT_ACC);
    tft.drawCircle(x, y, 8, C_TEXT_ACC);
}

static void _waitRawTap(int &rawX, int &rawY) {
    // Drain any existing touch
    while (_ts.touched()) delay(20);
    delay(80);
    // Wait for press
    while (!_ts.touched()) delay(20);
    delay(60);  // debounce
    // Average readings while held
    long sumX = 0, sumY = 0;
    int n = 0;
    unsigned long t = millis();
    while (_ts.touched() && millis() - t < 600) {
        TS_Point p = _ts.getPoint();
        sumX += p.x; sumY += p.y;
        n++;
        delay(20);
    }
    rawX = (n > 0) ? (int)(sumX / n) : 2000;
    rawY = (n > 0) ? (int)(sumY / n) : 2000;
}

void touch_runCalibration(TFT_eSPI &tft) {
    // ── Point 1: top-left ─────────────────────────────────────────────
    tft.fillScreen(C_BG);
    tft.setTextDatum(TC_DATUM);
    tft.setTextFont(2);
    tft.setTextColor(C_TEXT_W, C_BG);
    tft.drawString("Touch Calibration", 160, 10);
    tft.setTextFont(1);
    tft.setTextColor(C_TEXT_DIM, C_BG);
    tft.drawString("Tap the crosshair precisely", 160, 35);
    _drawCrosshair(tft, 20, 20);

    int rx1, ry1;
    _waitRawTap(rx1, ry1);

    // Flash confirmation
    tft.fillCircle(20, 20, 8, C_TEXT_OK);
    delay(300);

    // ── Point 2: bottom-right ─────────────────────────────────────────
    tft.fillScreen(C_BG);
    tft.setTextDatum(TC_DATUM);
    tft.setTextFont(2);
    tft.setTextColor(C_TEXT_W, C_BG);
    tft.drawString("Touch Calibration", 160, 10);
    tft.setTextFont(1);
    tft.setTextColor(C_TEXT_DIM, C_BG);
    tft.drawString("Tap the crosshair precisely", 160, 35);
    _drawCrosshair(tft, 299, 219);

    int rx2, ry2;
    _waitRawTap(rx2, ry2);

    tft.fillCircle(299, 219, 8, C_TEXT_OK);
    delay(300);

    // ── Compute new calibration ───────────────────────────────────────
    // Point A at screen (20,  20):  rx1=p.x=adc_x (large≈3800), ry1=p.y=adc_y (small≈200)
    // Point B at screen (299, 219): rx2=p.x=adc_x (small≈200),  ry2=p.y=adc_y (large≈3800)
    //
    // Mapping: sx = map(rawX=p.x, _calXMax, _calXMin, 0, 320)
    //          sy = map(rawY=p.y, _calYMin, _calYMax, 0, 240)
    //
    // span_x = rx1 - rx2  (p.x DECREASES left→right, so rx1 > rx2)
    // span_y = ry2 - ry1  (p.y INCREASES top→bottom,  so ry2 > ry1)

    int span_x = rx1 - rx2;   // p.x at left (large) minus p.x at right (small)
    int span_y = ry2 - ry1;   // p.y at bottom (large) minus p.y at top (small)

    // Sanity: both spans must be positive (confirms the physical axis directions)
    if (span_x > 200 && span_y > 100) {
        // Extrapolate to screen edges (0,0) and (319,239).
        // Values may be slightly outside [0,4095] — that is expected and fine.
        _calXMax = rx1 + span_x * 20 / 279;   // p.x at sx=0  (left  edge)
        _calXMin = rx2 - span_x * 20 / 279;   // p.x at sx=319 (right edge)
        _calYMin = ry1 - span_y * 20 / 199;   // p.y at sy=0  (top   edge)
        _calYMax = ry2 + span_y * 20 / 199;   // p.y at sy=239 (bottom edge)

        // Wide clamp — allows natural extrapolation beyond ADC range
        _calXMax = constrain(_calXMax, -500, 4600);
        _calXMin = constrain(_calXMin, -500, 4600);
        _calYMin = constrain(_calYMin, -500, 4600);
        _calYMax = constrain(_calYMax, -500, 4600);

        _calSave();

        tft.fillScreen(C_BG);
        tft.setTextDatum(MC_DATUM);
        tft.setTextFont(2);
        tft.setTextColor(C_TEXT_OK, C_BG);
        tft.drawString("Calibration saved!", 160, 110);
        tft.setTextFont(1);
        tft.setTextColor(C_TEXT_DIM, C_BG);
        tft.drawString("Continuing...", 160, 135);
    } else {
        // Bad readings — keep existing calibration
        tft.fillScreen(C_BG);
        tft.setTextDatum(MC_DATUM);
        tft.setTextFont(2);
        tft.setTextColor(C_TEXT_ERR, C_BG);
        tft.drawString("Calibration failed", 160, 110);
        tft.setTextFont(1);
        tft.setTextColor(C_TEXT_DIM, C_BG);
        tft.drawString("Using previous values", 160, 135);
    }
    delay(1200);
}
