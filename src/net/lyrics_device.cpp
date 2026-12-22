#include "lyrics_device.h"

#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <NetworkClientSecure.h>

#include <mutex>

#include "lyrics_device_rules.h"
#include "net.h"
#include "settings.h"

namespace net::lyricsdevice {
namespace {

uint32_t g_nextTry = 0;   // device token: 0 = now
int g_failures = 0;

std::mutex g_linkLock;
Link g_link;
String g_poll;            // the link's poll secret: RAM only, never logged
uint32_t g_nextPoll = 0, g_pollEvery = 5000;
volatile bool g_linkRequested = false, g_linkCancelled = false;

struct Reply {
    int code = -100;
    long retryAfter = 0;
    String body;
};

// One HTTPS POST of a small JSON body; the platform's answers are small too.
Reply post(const char *url, const String &json, const String &bearer) {
    Reply r;
    NetworkClientSecure secure;
    secure.useBuiltinCACertBundle();
    HTTPClient http;
    http.setConnectTimeout(3000);
    http.setTimeout(8000);
    http.setReuse(false);
    http.useHTTP10(true);
    static const char *keep[] = {"Retry-After"};
    http.collectHeaders(keep, 1);
    if (!http.begin(secure, url)) return r;
    http.addHeader("Content-Type", "application/json");
    if (bearer.length()) http.addHeader("Authorization", "Bearer " + bearer);
    r.code = http.POST(json);
    if (r.code > 0) r.body = http.getString();
    r.retryAfter = http.header("Retry-After").toInt();
    http.end();
    return r;
}

String why(int code) { return code < 0 ? HTTPClient::errorToString(code) : "HTTP " + String(code); }

void setLink(const Link &l) {
    std::lock_guard<std::mutex> g(g_linkLock);
    g_link = l;
}

void askForLink(uint32_t now) {
    settings::Settings s = settings::get();
    // A panel with a device token says so: accepting then revokes it on the platform.
    Reply r = post(LINK_URL, "{}", isDeviceToken(s.lyricsToken) ? s.lyricsToken : String());
    JsonDocument doc;
    Link l;
    if (r.code == 201 && !deserializeJson(doc, r.body)) {
        l.code = doc["code"] | "";
        l.url = doc["url"] | "";
        g_poll = doc["poll"] | "";
        uint32_t ttl = doc["expires_in"] | 600;
        g_pollEvery = (uint32_t)(doc["interval"] | 5) * 1000;
        if (l.url.startsWith("https://") && l.code.length() && g_poll.length()) {
            l.state = Link::State::Waiting;
            l.expiresAt = now + ttl * 1000;
            g_nextPoll = now + g_pollEvery;
            Serial.printf("[lyrics] link this panel: open %s and accept (code %s, %u min)\n", l.url.c_str(),
                          l.code.c_str(), (unsigned)(ttl / 60));
            setLink(l);
            return;
        }
    }
    l.state = Link::State::Failed;
    l.problem = why(r.code);
    Serial.printf("[lyrics] link: TextFromTrack did not answer (%s)\n", l.problem.c_str());
    setLink(l);
}

void pollLink(uint32_t now) {
    Link l = link();
    if ((int32_t)(now - l.expiresAt) >= 0) {
        l.state = Link::State::Failed;
        l.problem = "";
        g_poll = "";
        Serial.println("[lyrics] link: the code expired");
        setLink(l);
        return;
    }
    if ((int32_t)(now - g_nextPoll) < 0) return;
    g_nextPoll = now + g_pollEvery;
    Reply r = post(POLL_URL, "{\"poll\":\"" + g_poll + "\"}", String());
    JsonDocument doc;
    if (r.code == 200 && !deserializeJson(doc, r.body)) {
        String token = doc["token"] | "";
        if (String(doc["status"] | "") != "linked" || !startsWith(token, "tft_pat_")) return;   // pending
        settings::Settings s = settings::get();
        if (!isTftLyrics(s.lyricsUrl)) settings::setLyricsUrl(LYRICS_URL);
        settings::setLyricsToken(token);
        g_poll = "";
        l.state = Link::State::Linked;
        setLink(l);
        Serial.println("[lyrics] linked to the listener's TextFromTrack account");
        relookupLyrics();
        return;
    }
    if (r.code == 410) {
        l.state = Link::State::Failed;
        l.problem = "";
        g_poll = "";
        Serial.println("[lyrics] link: the code expired or was used");
        setLink(l);
    }
    // Anything else (no network for a moment): ask again at the next interval, until it expires.
}

void tickDeviceToken(uint32_t now) {
    if (g_nextTry && (int32_t)(now - g_nextTry) < 0) return;
    settings::Settings s = settings::get();
    if (!needsDeviceToken(s.lyricsUrl, s.lyricsToken)) return;
    Reply r = post(DEVICES_URL, "{\"kind\":\"tft-panel\"}", String());
    String token;
    JsonDocument doc;
    if (r.code == 201 && !deserializeJson(doc, r.body)) token = doc["token"] | "";
    if (r.code == 201 && isDeviceToken(token)) {
        settings::setLyricsToken(token);
        g_failures = 0;
        g_nextTry = 0;
        Serial.println("[lyrics] TextFromTrack gave this panel its lyrics token (no account)");
        relookupLyrics();
        return;
    }
    uint32_t wait = retryDelayMs(r.code, r.retryAfter, g_failures++);
    g_nextTry = now + wait;
    if (!g_nextTry) g_nextTry = 1;
    Serial.printf("[lyrics] no lyrics token from TextFromTrack yet (%s), asking again in %lu min\n",
                  why(r.code).c_str(), (unsigned long)(wait / 60000));
}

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

void startLink() {
    Link l;
    l.state = Link::State::Asking;
    setLink(l);
    g_linkCancelled = false;
    g_linkRequested = true;
}

void cancelLink() {
    g_linkRequested = false;
    g_linkCancelled = true;
}

Link link() {
    std::lock_guard<std::mutex> g(g_linkLock);
    return g_link;
}

void tick(uint32_t now) {
    if (g_linkCancelled) {
        g_linkCancelled = false;
        g_poll = "";
        setLink(Link());
    }
    if (g_linkRequested) {
        g_linkRequested = false;
        askForLink(now);
    } else if (link().state == Link::State::Waiting) {
        pollLink(now);
    }
    tickDeviceToken(now);
}

}  // namespace net::lyricsdevice
