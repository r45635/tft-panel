#include "http_get.h"

#include <HTTPClient.h>
#include <NetworkClientSecure.h>
#include <WiFi.h>

#include "../version.h"
#include "http_reader.h"
#include "http_redirect.h"

namespace net::httpget {
namespace {

// One request to one address; returns the status, leaving `http` ready to read on 200.
int openOnce(HTTPClient &http, NetworkClientSecure &secure, WiFiClient &plain, const String &url,
             const String &bearer, uint32_t timeoutMs, String &message) {
    bool https = url.startsWith("https://");
    if (https) secure.useBuiltinCACertBundle();   // the roots the update check already trusts
    // Our own name, not the Arduino default. 🪤 A CDN in front of a news feed (cbc.ca, Akamai)
    // accepts the connection and then never answers an unknown agent such as "ESP32HTTPClient",
    // which reads as a read timeout here; a plain product name gets through. No URL in it: some
    // of them refuse that too, and nothing about the owner belongs in a request to a stranger.
    http.setUserAgent(String("TFT-Panel/") + FW_VERSION);
    http.setConnectTimeout(3000);
    http.setTimeout(timeoutMs);
    http.setReuse(false);
    http.useHTTP10(true);          // no chunked encoding: read straight from the socket
    // Redirects are followed by open() below: HTTPClient's own following refuses http → https,
    // a 308 and a relative Location (http_redirect.h).
    http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
    if (!(https ? http.begin(secure, url) : http.begin(plain, url))) {
        message = "bad address";
        return -100;
    }
    if (bearer.length()) http.addHeader("Authorization", "Bearer " + bearer);
    int code = http.GET();
    if (code < 0) message = HTTPClient::errorToString(code);
    else if (code != 200) message = "HTTP " + String(code);
    return code;
}

// Follows redirects hop by hop; the bearer goes along only while the origin stays the same.
int open(HTTPClient &http, NetworkClientSecure &secure, WiFiClient &plain, const String &url, const String &bearer,
         uint32_t timeoutMs, String &message) {
    String current = url;
    for (int hop = 0;; hop++) {
        int code = openOnce(http, secure, plain, current,
                            redirect::sameOrigin(url, current) ? bearer : String(), timeoutMs, message);
        if (!redirect::isRedirect(code)) return code;
        String next = redirect::resolve(current, http.getLocation());
        if (!next.length()) return code;   // "HTTP 301": nowhere we can go
        if (hop + 1 >= redirect::MAX_HOPS) {
            message = "too many redirects";
            return code;
        }
        http.end();
        // Without the query: a typed address may carry a key there.
        int q = next.indexOf('?');
        Serial.printf("[http] %d, following to %s\n", code, (q < 0 ? next : next.substring(0, q)).c_str());
        current = next;
    }
}

}  // namespace

Result json(const String &url, JsonDocument &doc, const String &bearer, uint32_t timeoutMs) {
    Result r;
    NetworkClientSecure secure;
    WiFiClient plain;
    HTTPClient http;
    r.code = open(http, secure, plain, url, bearer, timeoutMs, r.message);
    if (r.code == 200) {
        PatientReader body(http, timeoutMs);
        DeserializationError err = deserializeJson(doc, body);
        if (err) {
            r.code = -101;
            r.message = String("bad answer (") + err.c_str() + ")";
        }
    }
    if (r.code != -100) http.end();
    return r;
}

Result text(const String &url, String &out, size_t maxBytes, const String &bearer, uint32_t timeoutMs) {
    Result r;
    out = "";
    NetworkClientSecure secure;
    WiFiClient plain;
    HTTPClient http;
    r.code = open(http, secure, plain, url, bearer, timeoutMs, r.message);
    if (r.code == 200) {
        WiFiClient *stream = http.getStreamPtr();
        out.reserve(maxBytes > 4096 ? 4096 : maxBytes);
        uint32_t deadline = millis() + timeoutMs;
        uint8_t buf[512];
        while (out.length() < maxBytes && millis() < deadline && (http.connected() || stream->available())) {
            int n = stream->read(buf, sizeof buf);
            if (n > 0) {
                size_t room = maxBytes - out.length();
                out.concat((const char *)buf, (size_t)n < room ? (size_t)n : room);
            } else {
                delay(2);
            }
        }
    }
    if (r.code != -100) http.end();
    return r;
}

}  // namespace net::httpget
