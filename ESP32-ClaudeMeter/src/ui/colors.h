#pragma once
#include <stdint.h>

// ── Background ────────────────────────────────────────────────────────
// Dark navy  RGB(12,14,28)
#define C_BG         0x0863
// Panel divider / border  RGB(44,50,72)
#define C_BORDER     0x2B29

// ── Clawd body (per mood, index 1 in sprite palette) ─────────────────
// Idle     warm coral  #E8875A
#define C_BODY_IDLE  0xEC2B
// Working  orange      #F07020
#define C_BODY_WORK  0xF384
// Busy     vivid red-orange  #F03000
#define C_BODY_BUSY  0xF182
// Tired    muted dark coral  #B04040
#define C_BODY_TIRE  0xB208

// ── Sprite fixed colours ──────────────────────────────────────────────
// Outline dark  #1C0A0A
#define C_OUTLINE    0x1841
// Eye white
#define C_EYE_W      0xFFFF
// Pupil
#define C_PUPIL      0x0000
// Blush pink  #FFB4B4
#define C_BLUSH      0xFDB6
// Accent amber (sparkle / sweat)  #FFBF47
#define C_ACCENT     0xFDE8

// ── Progress bar colours ──────────────────────────────────────────────
// 0-50 %   green
#define C_BAR_LO     0x07E0
// 50-75 %  yellow
#define C_BAR_MID    0xFFE0
// 75-90 %  orange
#define C_BAR_HI     0xFD20
// 90-100 % red
#define C_BAR_CRIT   0xF800
// Bar background (empty part)
#define C_BAR_BG     0x2945

// ── Text ─────────────────────────────────────────────────────────────
#define C_TEXT_W     0xFFFF
#define C_TEXT_DIM   0x8C71
#define C_TEXT_ACC   0xFDE8   // amber accent
#define C_TEXT_OK    0x07E0   // green
#define C_TEXT_ERR   0xF800   // red

// ── Status bar ───────────────────────────────────────────────────────
#define C_STATUS_BG  0x0841

// ── Utility ──────────────────────────────────────────────────────────
static inline uint16_t barColor(float pct) {
    if (pct >= 0.90f) return C_BAR_CRIT;
    if (pct >= 0.75f) return C_BAR_HI;
    if (pct >= 0.50f) return C_BAR_MID;
    return C_BAR_LO;
}
