#include "backend_client.h"
#include "storage.h"
#include <WiFiClient.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>

static String _baseUrl;
static String _jwt;

void backend_init(const String &url, const String &jwt) {
    _baseUrl = url;
    if (_baseUrl.endsWith("/")) _baseUrl.remove(_baseUrl.length() - 1);
    _jwt = jwt;
}

static HTTPClient _http;
static WiFiClient      _plain;
static WiFiClientSecure _tls;

// Start HTTP or HTTPS depending on the URL scheme.
// Root cause of "Invalid HTTP request received": passing WiFiClientSecure
// to an http:// backend causes uvicorn to receive a TLS handshake.
static bool _beginHttp(const String &url) {
    if (url.startsWith("https://")) {
        _tls.setInsecure();
        return _http.begin(_tls, url);
    }
    return _http.begin(_plain, url);
}

bool backend_fetchUsage(UsageData &dst) {
    dst = UsageData{};
    if (_baseUrl.isEmpty() || _jwt.isEmpty()) return false;

    _beginHttp(_baseUrl + "/api/usage");
    _http.addHeader("Authorization", "Bearer " + _jwt);
    _http.setTimeout(8000);

    int code = _http.GET();
    dst.httpCode = code;

    if (code != 200) {
        Serial.printf("[backend] GET /api/usage -> %d\n", code);
        _http.end();
        return false;
    }

    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, _http.getStream());
    _http.end();

    if (err) {
        Serial.printf("[backend] JSON error: %s\n", err.c_str());
        return false;
    }

    dst.util5h        = doc["session_5h"]["utilization"]      | 0.0f;
    dst.remain5h      = doc["session_5h"]["remaining"]         | 0;
    dst.resetMin5h    = doc["session_5h"]["resets_in_minutes"] | -1;

    dst.utilWeekly    = doc["weekly"]["utilization"]           | 0.0f;
    dst.remainWeekly  = doc["weekly"]["remaining"]             | 0;
    dst.resetDaysWeek = doc["weekly"]["resets_in_days"]        | -1;
    dst.resetHrsWeek  = doc["weekly"]["resets_in_hours"]       | -1;

    const char *st = doc["claude_status"] | "---";
    strncpy(dst.status, st, sizeof(dst.status) - 1);

    const char *ua = doc["updated_at"] | "";
    strncpy(dst.updatedAt, ua, sizeof(dst.updatedAt) - 1);

    dst.ok = true;
    return true;
}

bool backend_registerDevice(const String &url, const String &regToken,
                             const String &deviceId) {
    String base = url;
    if (base.endsWith("/")) base.remove(base.length() - 1);

    _beginHttp(base + "/api/devices/register");
    _http.addHeader("Content-Type", "application/json");
    _http.setTimeout(8000);

    JsonDocument body;
    body["register_token"] = regToken;
    body["device_id"]      = deviceId;
    String payload;
    serializeJson(body, payload);

    int code = _http.POST(payload);
    if (code != 200) {
        Serial.printf("[backend] register -> %d\n", code);
        _http.end();
        return false;
    }

    JsonDocument resp;
    deserializeJson(resp, _http.getStream());
    _http.end();

    const char *tok = resp["token"] | "";
    if (strlen(tok) == 0) return false;

    storage_saveJWT(String(tok));
    _jwt = String(tok);
    Serial.println("[backend] Device registered, JWT saved");
    return true;
}
