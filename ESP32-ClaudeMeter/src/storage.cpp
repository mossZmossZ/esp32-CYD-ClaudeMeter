#include "storage.h"
#include <Preferences.h>

static Preferences _prefs;

static void open()  { _prefs.begin(NVS_NS, false); }
static void close() { _prefs.end(); }

bool storage_hasWifi() {
    open();
    bool ok = _prefs.isKey(NVS_SSID) && _prefs.getString(NVS_SSID).length() > 0;
    close();
    return ok;
}
String storage_getSSID()    { open(); String s = _prefs.getString(NVS_SSID);    close(); return s; }
String storage_getPass()    { open(); String s = _prefs.getString(NVS_PASS);    close(); return s; }
String storage_getBackend() { open(); String s = _prefs.getString(NVS_BACKEND); close(); return s; }
String storage_getJWT()     { open(); String s = _prefs.getString(NVS_JWT);     close(); return s; }

void storage_saveWifi(const String &ssid, const String &pass) {
    open();
    _prefs.putString(NVS_SSID, ssid);
    _prefs.putString(NVS_PASS, pass);
    close();
}
void storage_saveBackend(const String &url) { open(); _prefs.putString(NVS_BACKEND, url); close(); }
void storage_saveJWT(const String &t)       { open(); _prefs.putString(NVS_JWT, t);       close(); }

void storage_clearWifi() {
    open();
    _prefs.remove(NVS_SSID);
    _prefs.remove(NVS_PASS);
    _prefs.remove(NVS_JWT);
    close();
}
