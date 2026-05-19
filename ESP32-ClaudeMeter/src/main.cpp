#include <Arduino.h>
#include <TFT_eSPI.h>
#include <WiFi.h>
#include <time.h>
#include <Preferences.h>

#include "config.h"
#include "storage.h"
#include "backend_client.h"
#include "touch.h"
#include "screens/setup_screen.h"
#include "screens/main_screen.h"
#include "screens/settings_screen.h"

TFT_eSPI tft;

// ── App states ────────────────────────────────────────────────────────
enum AppState { S_SETUP, S_CONNECTING, S_MAIN, S_SETTINGS };
static AppState _state = S_SETUP;
static UsageData _data;
static unsigned long _lastPoll = 0;

// ── Boot helpers ──────────────────────────────────────────────────────
static void ledInit() {
    pinMode(LED_R, OUTPUT); digitalWrite(LED_R, HIGH);
    pinMode(LED_G, OUTPUT); digitalWrite(LED_G, HIGH);
    pinMode(LED_B, OUTPUT); digitalWrite(LED_B, LOW);  // blue = booting
}

static void tftInit() {
    pinMode(TFT_BL, OUTPUT);
    digitalWrite(TFT_BL, HIGH);
    tft.init();
    tft.setRotation(1);   // landscape
}

static void connectWifi(const String &ssid, const String &pass) {
    tft.fillScreen(0x0863);
    tft.setTextFont(2);
    tft.setTextColor(0xFFFF, 0x0863);
    tft.setTextDatum(MC_DATUM);
    tft.drawString("Connecting to WiFi...", 160, 110);
    tft.drawString(ssid, 160, 135);

    WiFi.mode(WIFI_STA);
    WiFi.begin(ssid.c_str(), pass.c_str());

    unsigned long t = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t < 15000) {
        delay(300);
    }

    if (WiFi.status() != WL_CONNECTED) {
        tft.drawString("Failed — check password", 160, 165);
        delay(3000);
    } else {
        Serial.printf("[WiFi] Connected: %s\n", WiFi.localIP().toString().c_str());
        // NTP
        configTime(NTP_GMT_OFFSET_SEC, NTP_DAYLIGHT_OFFSET, NTP_SERVER);
        Serial.println("[NTP] Syncing GMT+7...");
    }
}

static void ensureRegistered() {
    String jwt = storage_getJWT();
    if (jwt.length() > 10) return;   // already have JWT

    String backend  = storage_getBackend();
    Preferences p;
    p.begin("clawd", true);
    String regToken = p.getString("regtoken", "");
    p.end();

    if (regToken.isEmpty() || backend.isEmpty()) {
        Serial.println("[main] No regToken — skipping registration");
        return;
    }
    Serial.println("[main] Registering device with backend...");
    backend_registerDevice(backend, regToken, DEVICE_ID);
}

// ── setup() ──────────────────────────────────────────────────────────
void setup() {
    Serial.begin(115200);
    ledInit();
    tftInit();
    touch_init();

    if (!storage_hasWifi()) {
        setupScreen_run(tft);   // blocks until saved, then restarts
        return;
    }

    connectWifi(storage_getSSID(), storage_getPass());

    if (WiFi.status() != WL_CONNECTED) {
        // Could not connect — go back to setup
        storage_clearWifi();
        ESP.restart();
    }

    // Run touch calibration once after first successful WiFi connect
    if (!touch_isCalibrated()) {
        touch_runCalibration(tft);
    }

    ensureRegistered();

    backend_init(storage_getBackend(), storage_getJWT());

    mainScreen_init(tft);
    _state = S_MAIN;

    // Initial fetch
    backend_fetchUsage(_data);
    mainScreen_update(tft, _data);
    _lastPoll = millis();

    // LED: green = ready
    digitalWrite(LED_B, HIGH);
    digitalWrite(LED_G, LOW);

    Serial.println("[Main] Ready");
}

// ── loop() ───────────────────────────────────────────────────────────
void loop() {
    touch_update();

    // ── Main screen ───────────────────────────────────────────────────
    if (_state == S_MAIN) {
        mainScreen_tick(tft);

        // Periodic poll
        if (millis() - _lastPoll >= POLL_INTERVAL_MS) {
            _lastPoll = millis();
            if (backend_fetchUsage(_data)) {
                mainScreen_update(tft, _data);
            }
        }

        // Swipe down → settings
        if (touch_swipeDownDetected()) {
            _state = S_SETTINGS;
            settingsScreen_draw(tft);
        }
        return;
    }

    // ── Settings screen ───────────────────────────────────────────────
    if (_state == S_SETTINGS) {
        int tx, ty;
        if (touch_tappedAt(tx, ty)) {
            SettingsAction act = settingsScreen_handleTap(tx, ty);

            if (act == SA_WIFI_TOGGLE) {
                bool wifiOn = (WiFi.status() == WL_CONNECTED);
                bool doAction = true;
                if (wifiOn) {
                    // Confirm before disconnecting
                    doAction = settingsScreen_confirm(tft, "WiFi Off?",
                                                     "Disconnect from WiFi?");
                }
                if (doAction) {
                    if (wifiOn) { WiFi.disconnect(true); Serial.println("[Settings] WiFi OFF"); }
                    else        { WiFi.reconnect();      Serial.println("[Settings] WiFi reconnecting..."); }
                    delay(300);
                }
                settingsScreen_draw(tft);

            } else if (act == SA_RESET_WIFI) {
                if (settingsScreen_confirm(tft, "Reset Config?",
                                           "Erase WiFi + backend data")) {
                    storage_clearWifi();
                    ESP.restart();
                } else {
                    settingsScreen_draw(tft);
                }

            } else if (act == SA_CALIBRATE) {
                touch_runCalibration(tft);
                settingsScreen_draw(tft);

            } else if (act == SA_RESTART) {
                if (settingsScreen_confirm(tft, "Restart?",
                                           "ClaudeMeter will reboot")) {
                    ESP.restart();
                } else {
                    settingsScreen_draw(tft);
                }
            }
        }

        if (touch_swipeUpDetected()) {
            _state = S_MAIN;
            mainScreen_init(tft);
            mainScreen_update(tft, _data);
        }
    }
}
