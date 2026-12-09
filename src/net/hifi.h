// Hi-fi power: switching a music system on and off with the zone that plays on it.
//
// A HEOS network player (Denon, Marantz) answers a UPnP service, "ACT", on port 60006 of its own
// address. `SetDevicePowerState ON|OFF` switches the player; `SetExternalPowerState` switches the
// amplifier wired to it (IR control cable, trigger or network), as the profile the player keeps
// for it says (`GetExternalDeviceProfile`: deviceControl NONE = nothing wired). The HEOS app does
// exactly this: amplifier off then player off; player on then amplifier on. The player's own
// telnet `PWSTANDBY` puts it in standby without telling the amplifier (checked on a DNP-2000NE
// with a PMA-1700NE on its IR cable, 2026-12-08), and the music server offers no standby for it.
//
// Pure helpers here (host-tested in test/test_hifi): the SOAP texts, the profile, and the links
// that say which player belongs to which output, kept in settings as one text.
#pragma once

#include <Arduino.h>

#include <vector>

namespace net::hifi {

constexpr uint16_t PORT = 60006;
constexpr const char *CONTROL_PATH = "/ACT/control";
constexpr const char *SERVICE = "urn:schemas-denon-com:service:ACT:1";
// After the player is switched on, how long before the amplifier is: a player waking from
// standby needs a moment before its control output answers (5 s worked; at once was not tried).
constexpr uint32_t AMP_AFTER_PLAYER_MS = 4000;
// Before the music starts on a system just switched on: the amplifier's relays and its input.
constexpr uint32_t SETTLE_MS = 10000;

// What the player drives besides itself.
struct Profile {
    String control;   // "NONE" | "IR" | "HIFI_EXTERNAL" | "NETWORK" | "TRIGGER" | "CD_EXTERNAL"
    String type;      // "AVR" | "HIFI" | "SYSTEM"
    bool drivesAmp() const { return control.length() && control != "NONE" && type.length(); }
};

// `&lt;` and friends back to characters: the player escapes the XML it nests in an answer.
inline String unescape(String s) {
    s.replace("&lt;", "<");
    s.replace("&gt;", ">");
    s.replace("&quot;", "\"");
    s.replace("&apos;", "'");
    s.replace("&amp;", "&");
    return s;
}

// The text of the first <name>...</name> in `xml`, empty if there is none.
inline String tag(const String &xml, const char *name) {
    String open = String("<") + name + ">", close = String("</") + name + ">";
    int a = xml.indexOf(open);
    if (a < 0) return String();
    a += open.length();
    int b = xml.indexOf(close, a);
    return b < 0 ? String() : xml.substring(a, b);
}

inline Profile parseProfile(const String &answer) {
    String x = unescape(answer);
    Profile p;
    p.control = tag(x, "deviceControl");
    p.type = tag(x, "deviceType");
    return p;
}

// "ON" / "OFF" from a GetDevicePowerState answer: 1, 0, or -1 when it says neither.
inline int8_t parsePower(const String &answer) {
    String v = tag(answer, "devicePower");
    return v == "ON" ? 1 : v == "OFF" ? 0 : -1;
}

inline String envelope(const char *action, const String &args) {
    return String("<?xml version=\"1.0\" encoding=\"utf-8\"?>"
                  "<s:Envelope xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\" "
                  "s:encodingStyle=\"http://schemas.xmlsoap.org/soap/encoding/\"><s:Body><u:") +
           action + " xmlns:u=\"" + SERVICE + "\">" + args + "</u:" + action + "></s:Body></s:Envelope>";
}

inline String playerArgs(bool on) { return String("<devicePower>") + (on ? "ON" : "OFF") + "</devicePower>"; }

inline String ampArgs(const Profile &p, bool on) {
    return "<deviceType>" + p.type + "</deviceType><deviceControl>" + p.control +
           "</deviceControl><ipAddress>0.0.0.0</ipAddress><powerState>" + (on ? "ON" : "OFF") + "</powerState>";
}

// One output of the music server and the player that switches its system on and off.
struct Link {
    String outputId, outputName, device;   // device = the player's name as it announces itself
};

// "outputId\toutputName\tdevice\n" per link; a malformed line is skipped.
inline std::vector<Link> parseLinks(const String &text) {
    std::vector<Link> out;
    unsigned start = 0;
    while (start < text.length()) {
        int nl = text.indexOf('\n', start);
        unsigned end = nl < 0 ? text.length() : (unsigned)nl;
        String line = text.substring(start, end);
        start = end + 1;
        int t1 = line.indexOf('\t');
        int t2 = t1 < 0 ? -1 : line.indexOf('\t', t1 + 1);
        if (t1 <= 0 || t2 < 0 || (unsigned)t2 + 1 >= line.length()) continue;
        out.push_back({line.substring(0, t1), line.substring(t1 + 1, t2), line.substring(t2 + 1)});
    }
    return out;
}

inline String formatLinks(const std::vector<Link> &links) {
    String out;
    for (const Link &l : links) out += l.outputId + "\t" + l.outputName + "\t" + l.device + "\n";
    return out;
}

// The player linked to any of these outputs (a grouped zone has several), empty if none.
template <class Ids>
String deviceFor(const std::vector<Link> &links, const Ids &outputIds) {
    for (const auto &id : outputIds)
        for (const Link &l : links)
            if (l.outputId == id) return l.device;
    return String();
}

// Links `outputId` to `device` (empty device = unlink). Returns the new list.
inline std::vector<Link> withLink(std::vector<Link> links, const String &outputId, const String &outputName,
                                  const String &device) {
    for (size_t i = 0; i < links.size(); i++)
        if (links[i].outputId == outputId) {
            links.erase(links.begin() + i);
            break;
        }
    if (device.length()) links.push_back({outputId, outputName, device});
    return links;
}

// Two names for the same thing, as a person would type them: case, spaces and dashes aside.
inline bool sameName(const String &a, const String &b) {
    auto squeeze = [](const String &s) {
        String o;
        for (unsigned i = 0; i < s.length(); i++) {
            char c = s[i];
            if (c == ' ' || c == '-' || c == '_') continue;
            o += (char)tolower((unsigned char)c);
        }
        return o;
    };
    return a.length() && squeeze(a) == squeeze(b);
}

// The player a zone most likely plays on, when nobody linked one: the one whose name holds the
// zone's, or the zone's holds its ("DNP-2000NE" and "Denon DNP-2000NE"), if exactly one does.
// Empty when none or several match: "Denon Home 250" also names "Cuisine-Denon Home 250 Nathalie".
template <class Players>
String guess(const String &zoneName, const Players &players) {
    auto squeeze = [](const String &s) {
        String o;
        for (unsigned i = 0; i < s.length(); i++) {
            char c = s[i];
            if (c == ' ' || c == '-' || c == '_') continue;
            o += (char)tolower((unsigned char)c);
        }
        return o;
    };
    String z = squeeze(zoneName), found;
    if (z.length() < 3) return String();
    int exact = 0, partial = 0;
    String exactName, partialName;
    for (const auto &p : players) {
        String n = squeeze(p.name);
        if (n == z) {
            exact++;
            exactName = p.name;
        } else if (n.length() >= 3 && (n.indexOf(z) >= 0 || z.indexOf(n) >= 0)) {
            partial++;
            partialName = p.name;
        }
    }
    if (exact == 1) return exactName;
    if (exact == 0 && partial == 1) return partialName;
    return String();
}

// A link to this "device" says the zone has no hi-fi, whatever its name suggests.
constexpr const char *NO_DEVICE = "-";

// The player that switches a zone's system: the one linked to any of its outputs, else the guess.
template <class Ids, class Players>
String deviceForZone(const std::vector<Link> &links, const Ids &outputIds, const String &zoneName,
                     const Players &players) {
    String d = deviceFor(links, outputIds);
    if (d == NO_DEVICE) return String();
    return d.length() ? d : guess(zoneName, players);
}

}  // namespace net::hifi
