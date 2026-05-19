#pragma once
#include <Arduino.h>

struct UsageData {
    bool    ok             = false;
    float   util5h         = 0.0f;
    int     remain5h       = 0;
    int     resetMin5h     = -1;   // minutes until 5h reset
    float   utilWeekly     = 0.0f;
    int     remainWeekly   = 0;
    int     resetDaysWeek  = -1;
    int     resetHrsWeek   = -1;
    char    status[48]     = "---";
    char    updatedAt[24]  = "";
    int     httpCode       = 0;
};

// Call once after WiFi is up to set backend URL + JWT
void backend_init(const String &url, const String &jwt);

// Blocking HTTPS call; fills dst and returns true on success
bool backend_fetchUsage(UsageData &dst);

// Register device with backend; stores JWT to NVS on success
bool backend_registerDevice(const String &url, const String &registerToken,
                             const String &deviceId);
