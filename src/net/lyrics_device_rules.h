// Lyrics from TextFromTrack without an account: the rules, free of the network so a host test
// can hold them (test/test_lyrics_device). The request itself is lyrics_device.cpp.
//
// Opting in is setting the fallback lyrics server to TFT-LYRICS-API: the box on the setup portal
// and on the panel's page does exactly that, and so does typing the address by hand. While that
// server is set and no token is, the panel asks the platform once for a device token (250
// lookups a day, decided 2026-12-22). A personal token typed in the token field simply replaces
// it: that is how a listener who wants more uses their own account. Opting out takes the address
// away, and the device token with it (a personal token stays: it was typed, not given).
// Nothing here runs otherwise: the panel talks to a server of ours only on that opt-in.
//
// Templated on the string type like lyrics_ladder.h: Arduino's String on the board,
// std::string in the host test. Only length(), [] and construction from a literal are used.
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace net::lyricsdevice {

constexpr const char *LYRICS_URL = "https://lyrics.textfromtrack.com";
constexpr const char *DEVICES_URL = "https://app.textfromtrack.com/api/v1/devices";
constexpr const char *DEVICE_PREFIX = "tft_dev_";
constexpr const char *LINK_URL = "https://app.textfromtrack.com/api/v1/devices/link";
constexpr const char *POLL_URL = "https://app.textfromtrack.com/api/v1/devices/link/poll";

template <class S>
bool startsWith(const S &s, const char *p) {
    size_t i = 0;
    for (; p[i]; i++)
        if (i >= (size_t)s.length() || s[i] != p[i]) return false;
    return true;
}

// The address the box stands for, a trailing slash or not.
template <class S>
bool isTftLyrics(const S &url) {
    size_t n = 0;
    while (LYRICS_URL[n]) n++;
    size_t len = url.length();
    while (len > n && url[len - 1] == '/') len--;
    return len == n && startsWith(url, LYRICS_URL);
}

template <class S>
bool needsDeviceToken(const S &url, const S &token) {
    return isTftLyrics(url) && token.length() == 0;
}

template <class S>
bool isDeviceToken(const S &token) {
    return startsWith(token, DEVICE_PREFIX);
}

// What unticking the box leaves: not our server, and no device token (it is good for nothing else).
template <class S>
struct Settings {
    S url, token;
};
template <class S>
Settings<S> optOut(const S &url, const S &token) {
    return {isTftLyrics(url) ? S("") : url, isDeviceToken(token) ? S("") : token};
}

// When to ask again after a failed request. 429 says when (Retry-After, at least 10 min);
// anything else backs off from 10 min to 6 h, so a platform that offers none is not hammered.
inline uint32_t retryDelayMs(int code, long retryAfterS, int failures) {
    const uint32_t MIN_MS = 10UL * 60 * 1000, MAX_MS = 6UL * 3600 * 1000;
    if (code == 429 && retryAfterS > 0) {
        uint64_t ms = (uint64_t)retryAfterS * 1000;
        return ms < MIN_MS ? MIN_MS : ms > 24ULL * 3600 * 1000 ? 24UL * 3600 * 1000 : (uint32_t)ms;
    }
    uint64_t ms = (uint64_t)MIN_MS << (failures < 0 ? 0 : failures > 6 ? 6 : failures);
    return ms > MAX_MS ? MAX_MS : (uint32_t)ms;
}

}  // namespace net::lyricsdevice
