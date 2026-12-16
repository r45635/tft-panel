// Where the panel gets what it shows: one interface, one implementation chosen at startup.
//
// `source_companion.*` is the TextFromTrack companion over its LAN HTTP API, which is what the
// panel has always used. A second one talking to the music server directly can be added behind
// this interface without the rest of the firmware knowing: the net task owns the snapshot, the
// position clock, the covers and the commands, and a source only answers "what is playing".
//
// Everything here runs on the net task.
#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

#include <vector>

#include "net.h"
#include "net_internal.h"

namespace net {

enum class CmdType : uint8_t { Control, Volume, Zone, VolumeSet, Mute, Offset, Library, Seek, Queue, Group, SleepTimer, Transfer };

// A user action, queued from the UI so a tap never blocks it.
struct Command {
    CmdType type;
    int8_t direction;
    char arg[128];   // a search text, Find's "<name>\n<artist>", or an output id for the volume
    float value;     // commands (empty: every output of the zone)
};

// Whether a volume command (Volume, VolumeSet, Mute) is for this output: the one it names, or
// any when it names none.
inline bool forOutput(const Command &c, const OutputInfo &o) { return !c.arg[0] || o.id == c.arg; }

// What a source knows about the followed zone at one instant, in the terms the snapshot uses.
struct NowPlaying {
    String zoneId;
    String state;            // "playing" | "paused" | "loading" | "stopped"
    String title, artist, album, imageKey;
    uint32_t durationMs = 0;
    int32_t seekMs = 0;      // whole seconds, as the server reports them
    uint32_t sampleAtMs = 0; // local millis() at which `seekMs` was true
    int32_t slackMs = 0;     // how much to widen the position window (round trip, jitter)
    // How far past `seekMs` the true position can be at `sampleAtMs`: a whole second when the
    // position was asked for, nothing when the server pushed it as the second ticked over.
    int32_t quantumMs = 1000;
    bool canPlay = false, canPause = false, canNext = false, canPrevious = false, canSeek = false;
    std::vector<OutputInfo> outputs;
};

// What this source can do, for the screens that offer it.
struct Capabilities {
    bool lyrics = false;              // it can resolve lyrics at all
    bool lyricsOffsetPersist = false; // a per-track offset is remembered beyond this session
    bool queueAndGrouping = false;    // the play queue and zone grouping
};

class Source {
  public:
    virtual ~Source() = default;

    virtual const char *name() const = 0;          // "companion", "roon"...
    virtual Capabilities caps() const = 0;

    // --- Connection ---
    virtual bool ready() const = 0;                // a server is known and worth talking to
    // Looks for one. false = not yet; the caller waits and asks again.
    virtual bool connect(uint32_t now) = 0;
    virtual void reset() = 0;                      // forget the server and the session
    // Called every loop. A source that is pushed to reads its socket here; a polled one has
    // nothing to do.
    virtual void pump() {}

    // --- Following the playback ---
    // The zone list and the followed track, each on its own schedule. `refreshZones` returning
    // false means the caller should back off; it has already reported why.
    virtual bool zonesDue(uint32_t now) const = 0;
    virtual bool refreshZones() = 0;
    virtual bool nowPlayingDue(uint32_t now) const = 0;
    virtual void pollNowPlaying() = 0;
    virtual void zoneSelectionChanged() = 0;       // the followed zone was pinned or unpinned
    // A zone of this source plays, from the last thing it heard. Read by the automatic choice
    // (source_choice.h) whether or not this source is the one in use, so it is kept up to date
    // even while the source is asked quietly.
    virtual bool anyZonePlaying() const { return false; }
    // Its zones as last heard, built anew: for the zone list while this source is not the one
    // in use (the automatic choice shows both sides). nullptr when it has none.
    virtual std::shared_ptr<std::vector<ZoneInfo>> zoneList() const { return nullptr; }

    // --- Acting ---
    virtual void command(const Command &c) = 0;    // control, volume, mute, lyrics offset
    // Resolves the lyrics of what is playing and publishes them. false = this source has none,
    // and the caller will not retry.
    virtual bool fetchLyrics(const String &zoneId) = 0;
    // What to put on the screen when fetchLyrics() said no: the reason, in the listener's words,
    // or "" when there is nothing useful to say (the companion simply has none for this track).
    virtual String whyNoLyrics() const { return ""; }
    // true when the "no" above may change on its own - a companion starting on the network, a
    // server typed on the page - so the caller keeps looking once a minute.
    virtual bool lyricsMayAppear() const { return false; }

    // --- Music library (HAS_LIBRARY boards) ---
    // The body is already in the server's own terms (hierarchy, multi_session_key, item_key...).
    virtual internal::HttpResult browse(JsonDocument &body, JsonDocument &resp) = 0;
    virtual internal::HttpResult browseLoad(JsonDocument &body, JsonDocument &resp) = 0;

    // --- Play queue (HAS_QUEUE boards) ---
    // The zone's queue, at most 20 items, the playing track first; 202 = asked for, not here yet.
    // `queueSerial` changes when a pushed queue changed; `queueClosed` stops following it.
    virtual internal::HttpResult queue(const String &zoneId, QueueItems &out) {
        (void)zoneId, (void)out;
        return {501, "", "no queue with this source"};
    }
    virtual uint32_t queueSerial() const { return 0; }
    virtual void queueClosed() {}
    virtual internal::HttpResult playFromHere(const String &zoneId, uint32_t queueItemId) {
        (void)zoneId, (void)queueItemId;
        return {501, "", "no queue with this source"};
    }

#if BOARD_HAS_GROUPING
    // --- Zone grouping ---
    // Groups the outputs (the first one's queue plays on), or ungroups them.
    virtual internal::HttpResult groupOutputs(const std::vector<String> &outputIds, bool group) {
        (void)outputIds, (void)group;
        return {501, "", "no grouping with this source"};
    }
    // Moves what zone `fromId` plays (queue, track, position) to zone `toId`; `fromId` is left paused.
    virtual internal::HttpResult transferZone(const String &fromId, const String &toId) {
        (void)fromId, (void)toId;
        return {501, "", "no transfer with this source"};
    }
#endif

    // Full URL of a cover at `px` pixels, empty when there is nothing to fetch. Built on the net
    // task and passed to the cover task, which must never read a source's mutable state.
    virtual String imageUrl(const String &imageKey, int px) const = 0;
};

Source &source();   // the one in use, net task only

}  // namespace net
