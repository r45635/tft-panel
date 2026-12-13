// Which zone the panel follows, at each new zone list. Pure, so the host tests build it
// (test/test_zone_pick).
//
// 0. The music was just moved to another zone ("Play here", moved()): that zone, for
//    MOVE_GRACE_MS or until it plays, whatever its state - it stops a moment before it plays, and
//    the zone the music left must not win in between. A pin moves with the music.
// 1. The pinned zone, when the list has it.
// 2. The followed zone was grouped or split: the server gave it a new id, and its outputs moved.
//    Follow them (group::successor); the pin moves with them only if the zone that vanished was
//    the pinned one. The server may send the removal and the new zone in separate messages, so
//    when no zone holds them yet the panel keeps looking for SUCCESSOR_GRACE_MS, following some
//    other zone meanwhile without forgetting the outputs it is looking for.
// 3. The current zone while it plays, or while it has been paused for less than PAUSED_HOLD_MS:
//    pausing to regroup or to pick something in the library must not send the panel to another
//    room the moment someone plays there.
// 4. Else the first playing zone, the current one, the first with a track, the first.
#pragma once

#include <Arduino.h>

#include <vector>

#include "zone_group.h"

namespace net::pick {

constexpr uint32_t SUCCESSOR_GRACE_MS = 10000;
constexpr uint32_t PAUSED_HOLD_MS = 5 * 60 * 1000;
constexpr uint32_t MOVE_GRACE_MS = 10000;

// What the picker remembers between two lists (net task).
struct Memory {
    String zone;                     // the zone followed last
    std::vector<String> outputs;     // its outputs: where to find it again after a group change
    bool wasPinned = false;          // it was the pinned zone (only then does the pin move)
    uint32_t lostAt = 0;             // it vanished with no successor yet; 0 = not looking
    uint32_t pausedSince = 0;        // it has been paused since; 0 = not paused
    String movedTo;                  // the music was sent to this zone ("Play here")
    uint32_t movedAt = 0;            // when; 0 = no move under way
};

// The music is being sent to zone `to`: follow it there (rule 0). `cancelMove` when the server
// refused.
inline void moved(Memory &mem, const String &to, uint32_t now) {
    mem.movedTo = to;
    mem.movedAt = now ? now : 1;
}
inline void cancelMove(Memory &mem) { mem.movedAt = 0; }

struct Choice {
    int index = -1;    // into the list; -1 = the list is empty
    bool pinned = false;
    String newPin;     // the pin moved to this zone (save it); empty = unchanged
};

// `outputsOf(zone)` gives a zone's output ids (none on a board without grouping).
template <class Zones, class OutputsOf>
Choice choose(const Zones &zones, const String &pinned, const String &current, Memory &mem, uint32_t now,
              OutputsOf outputsOf) {
    Choice c;
    int cur = -1, firstPlaying = -1, firstLoaded = -1, i = 0;
    for (const auto &z : zones) {
        if (pinned.length() && z.id == pinned) c.index = i;
        if (z.id == current) cur = i;
        if (firstPlaying < 0 && z.state == "playing") firstPlaying = i;
        if (firstLoaded < 0 && z.title.length()) firstLoaded = i;
        i++;
    }
    int count = i;
    if (!count) return c;
    c.pinned = c.index >= 0;

    if (mem.movedAt && now - mem.movedAt >= MOVE_GRACE_MS) mem.movedAt = 0;   // it never started
    if (mem.movedAt) {
        int i = 0;
        for (const auto &z : zones) {
            if (z.id == mem.movedTo) {
                c.index = i;
                mem.lostAt = 0;
                if (pinned.length()) {
                    c.pinned = true;
                    if (pinned != z.id) c.newPin = z.id;
                }
                if (z.state == "playing") mem.movedAt = 0;   // it plays: rule 3 keeps it now
                break;
            }
            i++;
        }
    }

    if (mem.lostAt && now - mem.lostAt >= SUCCESSOR_GRACE_MS) mem.lostAt = 0;   // gave up
    bool searching = c.index < 0 && mem.outputs.size() && (cur < 0 || mem.lostAt);
    if (searching) {
        int found = group::successor(mem.outputs, zones, outputsOf);
        if (found >= 0) {
            c.index = found;
            mem.lostAt = 0;
            if (pinned.length() && mem.wasPinned) {
                c.pinned = true;
                const auto &z = *(zones.begin() + found);
                if (z.id != pinned) c.newPin = z.id;
            }
        } else if (!mem.lostAt) {
            mem.lostAt = now ? now : 1;   // start looking: it may come in the next message
        }
    }

    if (c.index < 0 && cur >= 0) {
        const auto &z = *(zones.begin() + cur);
        bool paused = z.state == "paused";
        if (z.id != mem.zone || !paused) mem.pausedSince = 0;
        else if (!mem.pausedSince) mem.pausedSince = now ? now : 1;
        if (z.state == "playing" || z.state == "loading" || (paused && now - mem.pausedSince < PAUSED_HOLD_MS))
            c.index = cur;
    }
    if (c.index < 0) c.index = firstPlaying;
    if (c.index < 0) c.index = cur;
    if (c.index < 0) c.index = firstLoaded;
    if (c.index < 0) c.index = 0;

    const auto &z = *(zones.begin() + c.index);
    if (z.id != mem.zone) mem.pausedSince = 0;
    mem.zone = z.id;
    if (!mem.lostAt) {   // while looking, keep the outputs being looked for
        mem.outputs = outputsOf(z);
        mem.wasPinned = c.pinned;
    }
    return c;
}

}  // namespace net::pick
