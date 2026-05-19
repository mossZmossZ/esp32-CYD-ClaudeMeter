#pragma once
#include <Arduino.h>
#include <TFT_eSPI.h>

// Swipe thresholds (screen pixels)
#define SWIPE_MIN_DIST   60
#define SWIPE_TOP_ZONE   60    // touch must START in top 60px
#define SWIPE_BOT_ZONE   180   // touch must END below y=180

void touch_init();
void touch_update();         // call every loop()

bool touch_swipeDownDetected();   // top→bottom swipe (opens settings)
bool touch_swipeUpDetected();     // bottom→top swipe (closes settings)
bool touch_tappedAt(int &x, int &y);  // returns true once per tap

// Raw mapped screen coordinates of current touch
bool touch_getXY(int &x, int &y);

// Touch calibration
bool touch_isCalibrated();
// Shows a 2-point calibration UI and saves results to NVS.
// Call once after WiFi connects if !touch_isCalibrated().
void touch_runCalibration(TFT_eSPI &tft);
