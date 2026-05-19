#pragma once
#include <Arduino.h>

// NVS keys
#define NVS_NS          "clawd"
#define NVS_SSID        "ssid"
#define NVS_PASS        "pass"
#define NVS_BACKEND     "backend"
#define NVS_JWT         "jwt"

bool     storage_hasWifi();
String   storage_getSSID();
String   storage_getPass();
String   storage_getBackend();
String   storage_getJWT();

void     storage_saveWifi(const String &ssid, const String &pass);
void     storage_saveBackend(const String &url);
void     storage_saveJWT(const String &token);
void     storage_clearWifi();
