#pragma once
#include <TFT_eSPI.h>

// Blocks until WiFi credentials are submitted via captive portal.
// Saves ssid/pass/backendUrl/jwt to NVS and returns.
void setupScreen_run(TFT_eSPI &tft);
