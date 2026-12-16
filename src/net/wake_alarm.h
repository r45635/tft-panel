// The wake-up: at a chosen time on chosen days the followed zone plays, its volume rising from
// silence to the wake level over a minute. Pure (no clock, no network): the net task
// feeds it the local time and asks for the volume level. Host-tested in test/test_wake_alarm.
#pragma once

#include <Arduino.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <vector>

namespace net::wake {

constexpr uint32_t RAMP_MS = 60000;        // the volume rises over 1 min
constexpr float START_LEVEL = 0;           // from the floor: the volume before it is not known
constexpr uint32_t WATCH_MS = 120000;      // a hand on the volume this long after the rise still sets the wake level
constexpr int LATE_MIN = 5;                // a panel busy reconnecting at the minute still rings within 5 min
constexpr uint32_t SUNRISE_MS = 600000;    // the screen lights up over the 10 min before it rings
constexpr uint8_t EVERY_DAY = 0x7F, WEEKDAYS = 0x3E, WEEKENDS = 0x41;   // bit n = tm_wday n (0 = Sunday)
// Once: the next time the minute comes, whatever the day; then the wake-up turns itself off.
constexpr uint8_t ONCE = 0x80;

// The days as saved: no day at all becomes every day, and Once stays Once (an earlier check for
// "no weekday bit" turned Once into every day, v0.1.33).
inline uint8_t savedDays(uint8_t days) {
    if (days & ONCE) return ONCE;
    return (days & EVERY_DAY) ? (uint8_t)(days & EVERY_DAY) : EVERY_DAY;
}

// Why a wake-up made no sound, and whether the radio takes over on the zone's HEOS player. Only
// failures before any music: a zone that played and was then paused was stopped by a person.
enum class Failure {
    ZoneNotFound,   // the zone is not in the list (the music server down, the zone offline)
    NoZone,         // no zone at all to play in
    NoAnswer,       // the zone never became the followed one
    NeverPlayed,    // the play went out, and the zone stayed silent
    Stopped,        // it played, then stopped: someone did
};
inline const char *failureText(Failure f) {
    switch (f) {
        case Failure::ZoneNotFound: return "zone not found";
        case Failure::NoZone: return "no zone to play";
        case Failure::NoAnswer: return "the zone did not answer";
        case Failure::NeverPlayed: return "the zone stayed silent";
        default: return "the zone stopped";
    }
}
// `radioSet` = a wake-up radio is saved; `onRadio` = this wake-up already plays it (once per
// morning: a radio that fails is not tried again).
inline bool backupDue(Failure f, bool radioSet, bool onRadio) {
    return radioSet && !onRadio && f != Failure::Stopped;
}

// Whether it rings on that day of the week (tm_wday).
inline bool ringsOn(uint8_t days, int wday) { return (days & ONCE) || (days >> wday & 1); }

// Rings once a day, at `minute` (after midnight) or up to LATE_MIN later, on the days of `days`.
struct Alarm {
    // The day (tm_yday) and the minute it last rang: that ring rings once, and a time changed
    // after it (the same day) rings too - keying on the day alone silenced it (2026-12-09).
    int firedOn = -1;

    bool due(const tm &t, bool on, uint16_t minute, uint8_t days) {
        if (!on || t.tm_year + 1900 < 2025) return false;   // no clock yet: never guess
        if (!ringsOn(days, t.tm_wday)) return false;
        int now = t.tm_hour * 60 + t.tm_min, late = now - (int)minute;
        if (late < 0 || late >= LATE_MIN) return false;
        int key = t.tm_yday * 1440 + (int)minute;
        if (key == firedOn) return false;
        firedOn = key;
        return true;
    }
};

// Milliseconds until it next rings, if that is within a day; -1 otherwise (off, no clock, not
// today nor tomorrow).
inline int32_t msToRing(const tm &t, bool on, uint16_t minute, uint8_t days) {
    if (!on || t.tm_year + 1900 < 2025) return -1;
    int32_t nowMs = ((t.tm_hour * 60 + t.tm_min) * 60 + t.tm_sec) * 1000, ringMs = (int32_t)minute * 60000;
    if (ringMs > nowMs && ringsOn(days, t.tm_wday)) return ringMs - nowMs;
    if (ringMs <= nowMs && ringsOn(days, (t.tm_wday + 1) % 7)) return ringMs + 86400000 - nowMs;
    return -1;
}

// The sunrise before it rings: 0 at SUNRISE_MS before, 1 at the minute; -1 outside that window.
inline float sunrise(int32_t msToRing) {
    if (msToRing < 0 || msToRing > (int32_t)SUNRISE_MS) return -1;
    return 1 - (float)msToRing / SUNRISE_MS;
}

// The volume while it rises: a share of each output's wake level (1 = the wake level).
inline float rampLevel(uint32_t elapsedMs) {
    if (elapsedMs >= RAMP_MS) return 1;
    return START_LEVEL + (1 - START_LEVEL) * (float)elapsedMs / RAMP_MS;
}

// The wake level of each output, remembered across mornings (settings::wakeLevels): the volume at
// the ring is whatever was left the night before, so the rise climbs to this, not to that. Lines
// "output_id\tvalue\n"; a hand on the volume during the rise, or just after, replaces one.
struct Level {
    String id;
    float value;
};

inline std::vector<Level> parseLevels(const String &blob) {
    std::vector<Level> out;
    int at = 0;
    while (at < (int)blob.length()) {
        int tab = blob.indexOf('\t', at), nl = blob.indexOf('\n', at);
        if (tab < 0 || nl < 0 || tab > nl) break;
        if (tab > at) out.push_back({blob.substring(at, tab), blob.substring(tab + 1, nl).toFloat()});
        at = nl + 1;
    }
    return out;
}

inline String formatLevels(const std::vector<Level> &levels) {
    String blob;
    for (const Level &l : levels) blob += l.id + "\t" + String(l.value, 2) + "\n";
    return blob;
}

// The blob with `id` at `value` (replaced, or added at the end).
inline String withLevel(const String &blob, const String &id, float value) {
    std::vector<Level> levels = parseLevels(blob);
    bool found = false;
    for (Level &l : levels)
        if (l.id == id) {
            l.value = value;
            found = true;
        }
    if (!found) levels.push_back({id, value});
    return formatLevels(levels);
}

// The wake level of a zone, for its page: the first of its outputs with one ("4", "-23.5"), "+N"
// when more of them have one; "" when none has (the rise takes the volume it finds).
template <class Ids>
String levelText(const std::vector<Level> &saved, const Ids &outputIds) {
    String first;
    int more = 0;
    for (const auto &id : outputIds)
        for (const Level &l : saved)
            if (l.id == id) {
                if (!first.length()) {
                    char b[16];
                    snprintf(b, sizeof b, l.value == (float)(long)l.value ? "%.0f" : "%.1f", l.value);
                    first = b;
                } else {
                    more++;
                }
            }
    if (more) first += " +" + String(more);
    return first;
}

// Where the rise climbs to: the remembered wake level, else (an output's first wake-up) its
// current volume.
inline float targetLevel(const std::vector<Level> &saved, const String &id, float current) {
    for (const Level &l : saved)
        if (l.id == id) return l.value;
    return current;
}

// The zone to wake in: the one with the saved id; else, as a group change renames zones (a new id,
// "Bedroom + 1" for "Bedroom"), the one with the saved name, or the same name before " + ".
// -1 when it is gone.
inline String baseName(const String &n) {
    const char *plus = strstr(n.c_str(), " + ");
    return plus && plus != n.c_str() ? n.substring(0, plus - n.c_str()) : n;
}

template <class Zones>
int findZone(const Zones &zones, const String &id, const String &name) {
    int i = 0, byName = -1, byBase = -1;
    for (const auto &z : zones) {
        if (z.id == id) return i;
        if (byName < 0 && name.length() && z.name == name) byName = i;
        if (byBase < 0 && name.length() && baseName(z.name) == baseName(name)) byBase = i;
        i++;
    }
    return byName >= 0 ? byName : byBase;
}

// "7:30, weekdays" and the like, for the settings row, the page and the console.
inline const char *daysText(uint8_t days) {
    if (days & ONCE) return "once";
    days &= EVERY_DAY;
    return days == EVERY_DAY ? "every day" : days == WEEKDAYS ? "weekdays" : days == WEEKENDS ? "weekends" : "some days";
}

// In how many days it next rings (0 = today, 1 = tomorrow, up to 14), counting from `t`: the ring
// after the next one when that one is skipped. -1 if it will not ring (off, no day, no clock, a
// skipped once).
inline int daysToRing(const tm &t, bool on, uint16_t minute, uint8_t days, bool skip) {
    if (!on || t.tm_year + 1900 < 2025) return -1;
    if ((days & ONCE) && skip) return -1;
    int first = (int)minute > t.tm_hour * 60 + t.tm_min ? 0 : 1, found = 0;
    for (int d = first; d <= 14 + first; d++)
        if (ringsOn(days, (t.tm_wday + d) % 7) && found++ == (skip ? 1 : 0)) return d;
    return -1;
}

}  // namespace net::wake
