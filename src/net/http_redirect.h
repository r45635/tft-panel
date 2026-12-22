// Following an HTTP redirect: the rules, free of the network so a host test can hold them
// (test/test_http_redirect). The requests themselves are http_get.cpp.
//
// Arduino's HTTPClient follows a redirect only to the same scheme (http → https fails, which is
// how most old feed addresses move: http://www.lemonde.fr/rss/une.xml answers 301 to its https
// twin), never a 308, and never a relative Location such as "rss.xml". So http_get turns its
// own following off and does it here, for every hop: resolve the Location against the address
// that answered, at most MAX_HOPS times.
//
// A bearer token goes on to the next hop only when it stays on the same origin (scheme, host and
// port, as written): a token typed for one server is never handed to another one that a
// redirect names, nor sent in clear after an https address moved to http.
//
// Templated on the string type like lyrics_ladder.h: Arduino's String on the board,
// std::string in the host test. Only length(), [], += of a char and construction from a literal
// are used.
#pragma once

#include <stddef.h>

namespace net::redirect {

constexpr int MAX_HOPS = 5;

inline bool isRedirect(int code) {
    return code == 301 || code == 302 || code == 303 || code == 307 || code == 308;
}

inline char lower(char c) { return c >= 'A' && c <= 'Z' ? (char)(c - 'A' + 'a') : c; }

template <class S>
bool startsWithNoCase(const S &s, const char *p) {
    size_t i = 0;
    for (; p[i]; i++)
        if (i >= (size_t)s.length() || lower(s[i]) != p[i]) return false;
    return true;
}

template <class S>
S copy(const S &s, size_t from, size_t to) {
    S out("");
    for (size_t i = from; i < to && i < (size_t)s.length(); i++) out += s[i];
    return out;
}

// Where "scheme://host[:port]" ends in an absolute http(s) address, or 0 if it is not one.
template <class S>
size_t originEnd(const S &url) {
    size_t start;
    if (startsWithNoCase(url, "https://")) start = 8;
    else if (startsWithNoCase(url, "http://")) start = 7;
    else return 0;
    size_t i = start;
    while (i < (size_t)url.length() && url[i] != '/' && url[i] != '?' && url[i] != '#') i++;
    return i > start ? i : 0;
}

// The address a Location header points to, seen from `base` (the address that answered it).
// Empty when it cannot be followed: another scheme, or nothing usable.
template <class S>
S resolve(const S &base, const S &location) {
    size_t baseOrigin = originEnd(base);
    if (!baseOrigin) return S("");
    // A fragment is for the browser, never sent.
    size_t len = 0;
    while (len < (size_t)location.length() && location[len] != '#') len++;
    S loc = copy(location, 0, len);
    // Surrounding spaces are a server's slip, not part of the address.
    size_t a = 0, b = loc.length();
    while (a < b && (loc[a] == ' ' || loc[a] == '\t')) a++;
    while (b > a && (loc[b - 1] == ' ' || loc[b - 1] == '\t')) b--;
    loc = copy(loc, a, b);
    if (!loc.length()) return S("");

    if (startsWithNoCase(loc, "http://") || startsWithNoCase(loc, "https://")) {
        if (!originEnd(loc)) return S("");
        S out("");   // the scheme in lower case: HTTPClient knows no other
        for (size_t i = 0; i < (size_t)loc.length(); i++) out += loc[i] == ':' || i > 5 ? loc[i] : lower(loc[i]);
        return out;
    }
    if (loc.length() >= 2 && loc[0] == '/' && loc[1] == '/') {   // "//host/path": same scheme
        S out = copy(base, 0, base[4] == ':' ? 5 : 6);   // "http:" or "https:"
        for (size_t i = 0; i < (size_t)loc.length(); i++) out += loc[i];
        return originEnd(out) ? out : S("");
    }
    // Any other "scheme:" before the first '/' is not ours to follow.
    for (size_t i = 0; i < (size_t)loc.length() && loc[i] != '/' && loc[i] != '?'; i++)
        if (loc[i] == ':') return S("");

    S out = copy(base, 0, baseOrigin);
    if (loc[0] == '/') {
        for (size_t i = 0; i < (size_t)loc.length(); i++) out += loc[i];
        return out;
    }
    // Relative to the directory of the base path (its query left out).
    size_t pathEnd = baseOrigin;
    while (pathEnd < (size_t)base.length() && base[pathEnd] != '?' && base[pathEnd] != '#') pathEnd++;
    if (loc[0] == '?') {   // only a new query: the base path stays whole
        out = copy(base, 0, pathEnd);
    } else {
        size_t lastSlash = 0;
        for (size_t i = baseOrigin; i < pathEnd; i++)
            if (base[i] == '/') lastSlash = i;
        if (lastSlash) {
            for (size_t i = baseOrigin; i <= lastSlash; i++) out += base[i];
        } else {
            out += '/';
        }
    }
    for (size_t i = 0; i < (size_t)loc.length(); i++) out += loc[i];
    return out;
}

// Same scheme, host and port, as written (host compared without case).
template <class S>
bool sameOrigin(const S &a, const S &b) {
    size_t ea = originEnd(a), eb = originEnd(b);
    if (!ea || ea != eb) return false;
    for (size_t i = 0; i < ea; i++)
        if (lower(a[i]) != lower(b[i])) return false;
    return true;
}

}  // namespace net::redirect
