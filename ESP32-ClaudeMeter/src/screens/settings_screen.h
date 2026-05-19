#pragma once
#include <TFT_eSPI.h>

enum SettingsAction {
    SA_NONE,
    SA_WIFI_TOGGLE,    // turn WiFi on / off
    SA_RESET_WIFI,     // wipe credentials → back to setup QR
    SA_RESTART,        // restart ESP32
    SA_CALIBRATE       // re-run touch calibration
};

void          settingsScreen_draw(TFT_eSPI &tft);
SettingsAction settingsScreen_handleTap(int tx, int ty);

// Blocking confirmation modal — returns true if user taps Confirm, false for Cancel.
bool          settingsScreen_confirm(TFT_eSPI &tft,
                                     const char *title,
                                     const char *detail);
