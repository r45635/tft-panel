// The HEOS CLI: what a Denon or Marantz network player says about what it plays, whoever sends
// it - Spotify Connect, AirPlay, Bluetooth, a radio, its own inputs. The panel asks the player
// itself, so it needs no account, no token and no approval from the streaming service.
//
// The protocol (Denon's "HEOS CLI Protocol Specification"): one TCP socket to port 1255 of any
// player on the network, commands as `heos://group/command?key=value&...\r\n`, every answer one
// line of JSON `{"heos": {"command": ..., "result": "success"|"fail", "message": "k=v&..."},
// "payload": ...}`. Once `system/register_for_change_events` is on, the same socket carries events
// (`event/player_state_changed`...) between the answers. A player id (`pid`) can be negative.
//
// Pure helpers here (host-tested in test/test_heos): the command texts, the message field, and
// the payloads in the panel's own terms. The socket and the source live in source_heos.cpp.
#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <vector>

namespace net::heos {

constexpr uint16_t CLI_PORT = 1255;

using Pid = long long;

inline String pidText(Pid pid) {
    char b[24];
    snprintf(b, sizeof b, "%lld", pid);
    return String(b);
}
inline Pid pidFrom(const String &text) { return strtoll(text.c_str(), nullptr, 10); }

// "heos://player/get_play_state?pid=-1428708007\r\n". `args` is appended as it is.
inline String command(const char *path, const String &args = String()) {
    String s = String("heos://") + path;
    if (args.length()) s += "?" + args;
    return s + "\r\n";
}
inline String playerCommand(const char *path, Pid pid, const String &more = String()) {
    return command(path, "pid=" + pidText(pid) + (more.length() ? "&" + more : String()));
}

// A value inside a command: the CLI reads `&`, `=` and `%` as its own, so they go percent-encoded
// (HEOS CLI spec, "special characters"); a space too, which a URL may carry.
inline String encodeValue(const String &v) {
    String o;
    for (unsigned i = 0; i < v.length(); i++) {
        char c = v[i];
        if (c == '&') o += "%26";
        else if (c == '=') o += "%3D";
        else if (c == '%') o += "%25";
        else if (c == ' ') o += "%20";
        else o += c;
    }
    return o;
}

// Plays a URL (an internet radio) on a player: no HEOS account needed, unlike its Favorites and
// presets, which answer "User not logged in" on a player nobody signed in (2026-12-15).
inline String playStream(Pid pid, const String &url) {
    return playerCommand("browse/play_stream", pid, "url=" + encodeValue(url));
}

// The value of `key` in a "k=v&k2=v2" message, empty when absent. A value runs to the next `&`:
// the players put no `&` in theirs (a playback error's text uses spaces).
inline String messageValue(const String &message, const char *key) {
    String k = String(key) + "=";
    unsigned from = 0;
    while (from < message.length()) {
        int amp = message.indexOf('&', from);
        unsigned end = amp < 0 ? message.length() : (unsigned)amp;
        if (message.substring(from, end).startsWith(k.c_str())) return message.substring(from + k.length(), end);
        from = end + 1;
    }
    return String();
}

// The `heos` header of one line. `pending` = "command under process": the real answer follows.
struct Reply {
    String command;
    bool success = false;
    bool pending = false;
    String message;
    bool isEvent() const { return command.startsWith("event/"); }
};

inline Reply reply(JsonVariantConst doc) {
    JsonObjectConst h = doc["heos"];
    Reply r;
    r.command = h["command"] | "";
    r.message = h["message"] | "";
    r.success = String(h["result"] | "") == "success";
    r.pending = r.message.indexOf("command under process") >= 0;
    return r;
}

// The error a failed command names ("eid=13&text=Not Available"), for the status line.
inline String failureText(const Reply &r) {
    String text = messageValue(r.message, "text");
    return text.length() ? text : r.message.length() ? r.message : String("no answer");
}

// A player as `player/get_players` lists it.
struct Player {
    Pid pid = 0;
    String name, ip, model;
};

inline std::vector<Player> players(JsonVariantConst payload) {
    std::vector<Player> out;
    for (JsonObjectConst p : payload.as<JsonArrayConst>()) {
        Player pl;
        pl.pid = p["pid"] | (Pid)0;
        pl.name = p["name"] | "";
        pl.ip = p["ip"] | "";
        pl.model = p["model"] | "";
        if (pl.name.length()) out.push_back(pl);
    }
    return out;
}

// What a player plays, as `player/get_now_playing_media` says. `type` is "station" for most
// streams, a Spotify song included (DNP-2000NE firmware 3.139, 2026-12-14), so it decides
// nothing here: a radio repeats its name in `song` and `station`, a song carries album and
// artist. `sid` says which service it came from (1027 = one of the player's own inputs).
struct Media {
    String type;       // "song" | "station" | ""
    String title, artist, album, station, imageUrl;
    String mid;        // the media id: "inputs/hdmi_in_1" for an input, a track id otherwise
    int sid = 0;
    bool present() const { return title.length() > 0 || station.length() > 0; }
};

inline Media media(JsonVariantConst payload) {
    Media m;
    m.type = payload["type"] | "";
    m.title = payload["song"] | "";
    m.artist = payload["artist"] | "";
    m.album = payload["album"] | "";
    m.station = payload["station"] | "";
    m.imageUrl = payload["image_url"] | "";
    m.mid = payload["mid"] | "";
    m.sid = payload["sid"] | 0;
    if (!m.title.length() && m.station.length()) m.title = m.station;   // a radio: the station is the title
    return m;
}

// Spotify's album cover at 300 px instead of the 640 px a player hands over: the same picture
// under another size code in its CDN address (ab67616d0000b273 = 640, ab67616d00001e02 = 300).
// Spotify does not document these codes; any other address, or another kind of picture (a
// podcast's), comes back unchanged. For a board where a 640 px JPEG over HTTPS takes seconds.
inline String spotifyCover300(const String &url) {
    static const char *HOST = "https://i.scdn.co/image/", *BIG = "ab67616d0000b273", *MID = "ab67616d00001e02";
    if (!url.startsWith(HOST)) return url;
    size_t at = strlen(HOST);
    if (url.length() != at + 40 || url.substring(at, at + 16) != BIG) return url;
    return String(HOST) + MID + url.substring(at + 16);
}

// The service a `sid` stands for, in the words the HEOS app uses.
inline const char *serviceName(int sid) {
    switch (sid) {
        case 1: return "Pandora";
        case 2: return "Rhapsody";
        case 3: return "TuneIn";
        case 4: return "Spotify";
        case 5: return "Deezer";
        case 6: return "Napster";
        case 7: return "iHeartRadio";
        case 8: return "SiriusXM";
        case 9: return "SoundCloud";
        case 10: return "Tidal";
        case 13: return "Amazon Music";
        case 18: return "Qobuz";
        case 1024: return "a USB or network drive";
        case 1025: return "a HEOS playlist";
        case 1026: return "the history";
        case 1027: return "an input";   // AUX, optical, Bluetooth, the amplifier's own inputs
        case 1028: return "the favourites";
        default: return "";
    }
}

// One of the player's own inputs: HDMI (the TV), optical, AUX, an amplifier's input. A HEOS player
// says it "plays" for as long as the input is selected, so the TV would count as music all
// evening (2026-12-15). Bluetooth is a phone playing music: not an input in this sense.
inline bool isInput(const Media &m) { return m.sid == 1027 && m.mid.indexOf("bluetooth") < 0; }

// What a zone of the music server plays (or holds), to recognise its own stream on a player.
struct ServerTrack {
    String title, artist;
};

// The music server's own stream, seen through the player: Roon sends to a HEOS player as a local
// source (sid 1024, the cover on the player's own album-art server), so the player reports
// Roon's track as its own (a Denon Home 150 and a DNP-2000NE, 2026-12-15). It is the same music
// as the server's zone, not another source: it must not count as one, nor be offered as one (a
// play sent to the player cannot restart a stream the server was pushing: it stops at once).
inline bool fromServer(const Media &m, const std::vector<ServerTrack> &server) {
    if (m.sid != 1024 || !m.title.length()) return false;
    for (const ServerTrack &t : server) {
        if (t.title != m.title) continue;
        if (!t.artist.length() || !m.artist.length() || t.artist.indexOf(m.artist) >= 0 ||
            m.artist.indexOf(t.artist) >= 0)
            return true;
    }
    return false;
}

// The service on a zone row of the other side, in a word: "Spotify", "AirPlay"..., "TV / input".
inline String via(const Media &m) {
    if (m.sid == 1027) return m.mid.indexOf("bluetooth") >= 0 ? "Bluetooth" : "TV / input";
    String s = serviceName(m.sid);
    if (s.startsWith("a ") || s.startsWith("the ")) return String();   // nothing a person would call a service
    return s;
}

// "play" | "pause" | "stop" as a player says it, in the words the snapshot uses.
inline const char *panelState(const String &heosState) {
    if (heosState == "play") return "playing";
    if (heosState == "pause") return "paused";
    return "stopped";
}

// `event/player_now_playing_progress`: "pid=..&cur_pos=12345&duration=240000", in milliseconds.
struct Progress {
    Pid pid = 0;
    uint32_t positionMs = 0, durationMs = 0;
};

inline bool progress(const String &message, Progress &out) {
    String pid = messageValue(message, "pid"), pos = messageValue(message, "cur_pos");
    if (!pid.length() || !pos.length()) return false;
    out.pid = pidFrom(pid);
    out.positionMs = (uint32_t)strtoul(pos.c_str(), nullptr, 10);
    out.durationMs = (uint32_t)strtoul(messageValue(message, "duration").c_str(), nullptr, 10);
    return true;
}

}  // namespace net::heos
