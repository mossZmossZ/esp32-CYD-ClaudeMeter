#include "main_screen.h"
#include "../ui/colors.h"
#include "../ui/clawd_sprites.h"
#include "../config.h"
#include <math.h>
#include <time.h>

extern TFT_eSPI tft;

// ── Layout constants ──────────────────────────────────────────────────
#define LEFT_W      90    // left panel width
#define DIVX        91    // vertical divider x
#define RX          96    // right panel start x
#define RW         220    // right panel usable width (to x=316)
#define STAT_Y     202    // status bar top

// Clawd sprite area (80×86 sprite, ±3 float)
#define SPR_W       CLAWD_PX
#define SPR_H       (CLAWD_PX + 6)
#define SPR_X         5
#define SPR_Y        72    // (200 - SPR_H) / 2

// 5h usage block
#define LABEL_5H_Y   18
#define BAR_5H_Y     40
#define SUB_5H_Y     62

// Weekly block
#define LABEL_WK_Y  102
#define BAR_WK_Y    124
#define SUB_WK_Y    146

static TFT_eSprite *_sp = nullptr;
static UsageData    _data;
static unsigned long _lastAnim = 0;
static uint8_t      _frame    = 0;
static unsigned long _lastBlink = 0;

// ── Progress bar ──────────────────────────────────────────────────────
static void drawBar(int y, float pct, uint16_t fillColor) {
    int full = RW - 4;
    int fill = (int)(full * constrain(pct, 0.0f, 1.0f));
    tft.fillRect(RX,          y, full, 13, C_BAR_BG);
    tft.fillRect(RX,          y, fill, 13, fillColor);
    tft.drawRect(RX - 1,  y - 1, full + 2, 15, C_BORDER);
}

static void drawPct(float pct, int y) {
    char buf[8];
    snprintf(buf, sizeof(buf), "%d%%", (int)(pct * 100));
    tft.setTextDatum(TR_DATUM);
    tft.setTextFont(2);
    tft.setTextColor(C_TEXT_W, C_BG);
    tft.drawString(buf, RX + RW - 4, y);
    tft.setTextDatum(TL_DATUM);
}

static void drawResetMin(int minutes, int y) {
    char buf[32];
    if (minutes < 0) {
        snprintf(buf, sizeof(buf), "--");
    } else if (minutes >= 60) {
        snprintf(buf, sizeof(buf), "%dh %dm left", minutes / 60, minutes % 60);
    } else {
        snprintf(buf, sizeof(buf), "%dm left", minutes);
    }
    tft.setTextFont(1);
    tft.setTextColor(C_TEXT_ACC, C_BG);
    tft.drawString(buf, RX, y);
}

static void drawResetDay(int days, int hrs, int y) {
    char buf[32];
    if (days < 0) snprintf(buf, sizeof(buf), "--");
    else if (days > 0) snprintf(buf, sizeof(buf), "%dd %dh left", days, hrs);
    else snprintf(buf, sizeof(buf), "%dh left", hrs);
    tft.setTextFont(1);
    tft.setTextColor(C_TEXT_ACC, C_BG);
    tft.drawString(buf, RX, y);
}

// ── Static background ─────────────────────────────────────────────────
static void drawStatic() {
    tft.fillScreen(C_BG);
    tft.drawFastVLine(DIVX, 0, STAT_Y, C_BORDER);
    tft.drawFastHLine(0, STAT_Y, 320, C_BORDER);

    tft.setTextFont(2);
    tft.setTextColor(C_TEXT_W, C_BG);
    tft.setTextDatum(TL_DATUM);
    tft.drawString("5h Usage", RX, LABEL_5H_Y);
    tft.drawString("Weekly",   RX, LABEL_WK_Y);
}

// ── Status bar ────────────────────────────────────────────────────────
static void drawStatus(const UsageData &d) {
    tft.fillRect(0, STAT_Y + 1, 320, 39, C_STATUS_BG);

    // LED dot
    uint16_t dotColor = d.ok ? C_TEXT_OK : C_TEXT_ERR;
    tft.fillCircle(10, STAT_Y + 20, 5, dotColor);

    // Status text
    tft.setTextFont(2);
    tft.setTextColor(C_TEXT_W, C_STATUS_BG);
    tft.setTextDatum(TL_DATUM);
    tft.drawString(d.status[0] ? d.status : "---", 20, STAT_Y + 12);

    // Current time (NTP)
    struct tm ti;
    if (getLocalTime(&ti)) {
        char tbuf[12];
        strftime(tbuf, sizeof(tbuf), "%H:%M", &ti);
        tft.setTextDatum(TR_DATUM);
        tft.setTextColor(C_TEXT_DIM, C_STATUS_BG);
        tft.drawString(tbuf, 314, STAT_Y + 12);
        tft.setTextDatum(TL_DATUM);
    }
}

// ── Public API ────────────────────────────────────────────────────────
void mainScreen_init(TFT_eSPI &t) {
    _sp = new TFT_eSprite(&t);
    _sp->createSprite(SPR_W, SPR_H);
    drawStatic();
    ledcSetup(BL_LEDC_CHANNEL, BL_LEDC_FREQ, BL_LEDC_BITS);
    ledcAttachPin(TFT_BL, BL_LEDC_CHANNEL);
    ledcWrite(BL_LEDC_CHANNEL, 255);
    _lastBlink = millis();
}

void mainScreen_update(TFT_eSPI &t, const UsageData &d) {
    _data = d;

    // 5h block
    uint16_t c5 = barColor(d.util5h);
    drawPct(d.util5h, LABEL_5H_Y);
    drawBar(BAR_5H_Y, d.util5h, c5);
    drawResetMin(d.resetMin5h, SUB_5H_Y);

    // weekly block
    uint16_t cw = barColor(d.utilWeekly);
    drawPct(d.utilWeekly, LABEL_WK_Y);
    drawBar(BAR_WK_Y, d.utilWeekly, cw);
    drawResetDay(d.resetDaysWeek, d.resetHrsWeek, SUB_WK_Y);

    drawStatus(d);

    // RGB LED: green→yellow→red based on 5h util
    if (d.util5h >= 0.85f) {
        digitalWrite(LED_R, LOW);  digitalWrite(LED_G, HIGH); digitalWrite(LED_B, HIGH);
    } else if (d.util5h >= 0.60f) {
        digitalWrite(LED_R, LOW);  digitalWrite(LED_G, LOW);  digitalWrite(LED_B, HIGH);
    } else {
        digitalWrite(LED_R, HIGH); digitalWrite(LED_G, LOW);  digitalWrite(LED_B, HIGH);
    }
}

void mainScreen_tick(TFT_eSPI &t) {
    unsigned long now = millis();

    // Backlight gentle pulse
    uint8_t bl = (uint8_t)(215.0f + 40.0f * sinf(now / 2000.0f));
    ledcWrite(BL_LEDC_CHANNEL, bl);

    // Animate sprite at ~8 fps (slow 8-bit feel)
    if (now - _lastAnim >= 125) {
        _lastAnim = now;
        _frame = (_frame + 1) % CLAWD_FRAMES;
    }

    // Blink toggle every 4 s → use frame 1 (blink frame) briefly
    bool doBlink = (now - _lastBlink > 4500 && (now - _lastBlink) < 4650);
    if (now - _lastBlink > 4650) _lastBlink = now;

    uint8_t mood  = utilizationToMood(_data.util5h);
    uint8_t frame = doBlink ? 1 : _frame;

    int floatY = (int)(3.0f * sinf(now / 1200.0f));
    drawClawdFrame(_sp, mood, frame, floatY, C_BG);
    _sp->pushSprite(SPR_X, SPR_Y);
}
