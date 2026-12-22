#include "lyrics_device.h"

#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <NetworkClientSecure.h>

#include "lyrics_device_rules.h"
#include "net.h"
#include "settings.h"

namespace net::lyricsdevice {
namespace {

uint32_t g_nextTry = 0;   // 0: now
int g_failures = 0;

}  // namespace

bool optedIn() { return isTftLyrics(settings::get().lyricsUrl); }

void setOptIn(bool on) {
    settings::Settings s = settings::get();
    if (on) {
        if (!isTftLyrics(s.lyricsUrl)) settings::setLyricsUrl(LYRICS_URL);
        g_nextTry = 0;
        g_failures = 0;
        return;
    }
    Settings<String> left = optOut(s.lyricsUrl, s.lyricsToken);
    if (left.url != s.lyricsUrl) settings::setLyricsUrl(left.url);
    if (left.token != s.lyricsToken) settings::setLyricsToken(left.token);
}

void tick(uint32_t now) {
    if (g_nextTry && (int32_t)(now - g_nextTry) < 0) return;
    settings::Settings s = settings::get();
    if (!needsDeviceToken(s.lyricsUrl, s.lyricsToken)) return;

    NetworkClientSecure secure;
    secure.useBuiltinCACertBundle();
    HTTPClient http;
    http.setConnectTimeout(3000);
    http.setTimeout(8000);
    http.setReuse(false);
    http.useHTTP10(true);
    static const char *keep[] = {"Retry-After"};
    http.collectHeaders(keep, 1);
    int code = -100;
    long retryAfter = 0;
    String token;
    if (http.begin(secure, DEVICES_URL)) {
        http.addHeader("Content-Type", "application/json");
        code = http.POST("{\"kind\":\"tft-panel\"}");
        if (code == 201) {
            JsonDocument doc;
            if (!deserializeJson(doc, http.getString())) token = doc["token"] | "";
        }
        retryAfter = http.header("Retry-After").toInt();
        http.end();
    }
    if (code == 201 && isDeviceToken(token)) {
        settings::setLyricsToken(token);
        g_failures = 0;
        g_nextTry = 0;
        Serial.println("[lyrics] TextFromTrack gave this panel its lyrics token (no account)");
        relookupLyrics();
        return;
    }
    uint32_t wait = retryDelayMs(code, retryAfter, g_failures++);
    g_nextTry = now + wait;
    if (!g_nextTry) g_nextTry = 1;
    Serial.printf("[lyrics] no lyrics token from TextFromTrack yet (%s), asking again in %lu min\n",
                  code < 0 ? HTTPClient::errorToString(code).c_str() : ("HTTP " + String(code)).c_str(),
                  (unsigned long)(wait / 60000));
}

}  // namespace net::lyricsdevice
