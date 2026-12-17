// Network side of the panel: Wi-Fi, setup portal, companion discovery and polling.
// Runs in its own FreeRTOS task on core 0; the UI (core 1) reads immutable snapshots.
#pragma once

#include <Arduino.h>

#include <memory>
#include <vector>

#include "../app/cover.h"
#include "../app/lyrics.h"
#include "../layout.h"
#include "psram_text.h"
#include "weather.h"

namespace net {

// Cover thumbnail size (px, square box) — also the size fetched from the companion.
constexpr int COVER_THUMB_PX = layout::S(56);
// Big cover on the cover view (px, square box), fetched once per track; thumbnail and
// backdrop are derived from it.
constexpr int COVER_BIG_PX = layout::S(384);

enum class Phase : uint8_t {
    Setup,            // no Wi-Fi configured: setup portal only
    WifiConnecting,
    WifiFailed,       // credentials stored but the network refuses / is absent
    Discovering,      // looking for a companion on the LAN (mDNS)
    CompanionError,   // companion found or configured but not answering correctly
    Pairing,          // music server found, waiting for someone to enable the panel there
    Idle,             // connected, nothing playing in the followed zone
    Playing,          // a track is loaded (playing or paused)
};

enum class LyricsStatus : uint8_t { None, Loading, Found, NotFound, Instrumental, Error };

struct ZoneInfo {
    String id, name, state, title, artist;
    String via;   // a hi-fi player's source in a word ("Spotify", "TV / input"), empty otherwise
#if BOARD_HAS_GROUPING
    std::vector<String> outputIds;   // more than one = a group
    // The outputs every one of this zone's outputs can share a group with, as the music server
    // says (can_group_with_output_ids), space-separated: one allocation per zone, not one per id.
    // `groupableKnown` false = the source did not say.
    String groupable;
    bool groupableKnown = false;
    // A group's outputs by name, " + " between them ("Kitchen + Dining Room"); empty for a zone of
    // one output. The server's own name for a group is "Kitchen + 1".
    String outputNames;
#endif
};

struct OutputInfo {
    String id, name;
    String volumeType;        // "number" | "db" | "incremental" | "" (no volume control)
    float value = 0, min = 0, max = 0, step = 1;
    bool muted = false;
};

// A HEOS player heard on the network (src/net/hifi.h): what switches a hi-fi on and off.
struct HifiDevice {
    String name;          // as it announces itself, e.g. "Denon DNP-2000NE"
    int8_t power = -1;    // 1 on, 0 standby, -1 not asked yet / no answer
};

// A Wi-Fi network heard by the panel (2.4 GHz), strongest first, one entry per name.
struct WifiNet {
    String ssid;
    int8_t rssi = 0;
    bool open = false;   // no password
};

// The music library (boards with HAS_LIBRARY): one browse level as the panel shows it.
// Library text and lists live in PSRAM (psram_text.h): pages can hold hundreds of items.
struct LibItem {
    PStr title, subtitle;
    PStr itemKey;
    PStr hint;            // "list" (opens), "action_list" (playable: actions), "action", "header"
    PStr imageKey;
    bool prompt = false;  // asks for text (Roon's own search entry): the panel uses its Search tab
    std::shared_ptr<const Picture> thumb;   // filled in as thumbnails arrive
};
using LibItems = std::vector<LibItem, PsramAllocator<LibItem>>;

struct LibraryPage {
    uint32_t id = 0;              // changes when the items change, not when a thumbnail arrives
    String hierarchy;             // "search" | "browse"
    String query;                 // the search that opened it
    std::vector<String> path;     // level titles from the top
    int total = 0;                // items in this level (more than `items` until all are loaded)
    LibItems items;
    String actionsFor;            // title of the item whose actions are open, empty if none
    LibItems actions;
    bool loading = false;
    String message;               // result of an action, or an error
    bool error = false;
    uint32_t messageAt = 0;       // millis()
};

// Find = Search then open the one exact match (index 0 artist, 1 album; text "<name>\n<artist>").
enum class LibOp : uint8_t { Open, Close, Search, Browse, Find, Drill, Back, More, Actions, Action, CloseActions };

// The followed zone's play queue (HAS_QUEUE boards, either source): the playing track first, then
// what comes next. At most 20 items: the companion's own limit, and what the server is asked for.
struct QueueItem {
    uint32_t id = 0;          // queue_item_id: what "play from here" sends back
    PStr title, artist, imageKey;
    uint32_t durationS = 0;
    std::shared_ptr<const Picture> thumb;   // filled in as thumbnails arrive
};
using QueueItems = std::vector<QueueItem, PsramAllocator<QueueItem>>;

struct QueuePage {
    uint32_t id = 0;          // changes when the items change, not when a thumbnail arrives
    String zoneId;
    QueueItems items;
    bool loading = false;
    bool failed = false;      // the last load failed (the list is the one before, or empty)
    String message;           // result of "play from here", or an error
    bool error = false;
    uint32_t messageAt = 0;   // millis()
};

enum class QueueOp : uint8_t { Open, Close, Play };

struct Snapshot {
    Phase phase = Phase::WifiConnecting;
    String status;            // one human-readable line, with the reason on failure

    // Setup portal (soft AP), shown as QR codes when active.
    bool portalActive = false;
    String apSsid, apPass, apIp;

    String staIp;
    String companion;         // base URL in use, empty if none yet
    String sourceNote;        // what the automatic choice found; empty when chosen by hand
    String pairingHint;       // playing through the companion while the server waits for its approval
    String boxElsewhere;      // source chosen by hand: the hi-fi of the zone shown plays something the
                              // server does not (Spotify, AirPlay): that player's name; "" when not
#if BOARD_HAS_QUEUE || BOARD_HAS_GROUPING
    bool canQueueAndGroup = false;   // the source in use offers the queue and zone grouping
#endif

    // Last Wi-Fi scan (setup portal, on-screen Wi-Fi setup). `networksSerial` changes with it.
    std::shared_ptr<const std::vector<WifiNet>> networks;
    uint32_t networksSerial = 0;
    bool scanning = false;

    // Music library browsing (HAS_LIBRARY boards), null until first opened.
    std::shared_ptr<const LibraryPage> library;
    uint32_t librarySerial = 0;

    // Play queue (HAS_QUEUE boards), null until first opened.
    std::shared_ptr<const QueuePage> queue;
    uint32_t queueSerial = 0;

    // Followed zone and track.
    String zoneId, zoneName;
    bool zonePinned = false;
    String state;             // "playing" | "paused" | "loading" | "stopped"
    String title, artist, album;
    uint32_t durationMs = 0;
    bool canPlay = false, canPause = false, canNext = false, canPrevious = false, canSeek = false;
    std::vector<OutputInfo> outputs;                    // of the followed zone
    std::shared_ptr<const std::vector<ZoneInfo>> zones;  // every zone, refreshed every 5 s
    uint32_t zonesSerial = 0;
    // The automatic choice with a hi-fi (source_choice.h): the zones of the side not in use, to
    // pick one there by hand, and a heading for each side. Empty when there is no other side.
    std::shared_ptr<const std::vector<ZoneInfo>> otherZones;
    String zonesHeading, otherHeading;   // "On the hi-fi", "On the music server"

    // Track cover: thumbnail and backdrop (null = none / plain background).
    // `coverSerial` changes with either.
    std::shared_ptr<const Picture> bigCover, thumb, backdrop;
    uint32_t coverSerial = 0;

    // Sleep timer (src/net/sleep_timer.h): when the followed zone will be paused (millis(),
    // 0 = no timer), or 0 with `sleepWaitsSong` when it waits for the current song to end.
    uint32_t sleepEndsAtMs = 0;
    bool sleepWaitsSong = false;
    bool sleepSet = false;    // a timer is on (one of the states above or below)
    bool sleepPausing = false;      // the pause was sent; the levels come back in a moment
    bool sleepFinishSong = false;   // this timer lets the song playing at its end finish
    uint32_t sleepFromMs = 0;       // when the span to sleepEndsAtMs began (the ring's full length)
    bool wakeRinging = false;       // the wake-up is under way (finding its zone, or rising)
    // What the sleep timer says, in a few words ("pause in 12 min", "pause after this song",
    // "pausing"); empty without a timer. `now` = millis().
    String sleepText(uint32_t now) const {
        if (!sleepSet) return "";
        if (sleepWaitsSong) return "pause after this song";
        int32_t left = (int32_t)(sleepEndsAtMs - now);
        if (sleepPausing || !sleepEndsAtMs || left <= 0) return "pausing";
        return "pause in " + String((left + 59999) / 60000) + " min";
    }

    // Last failed user command (control, volume), shown for a few seconds.
    String commandError;
    uint32_t commandErrorAt = 0;

    // Position model: positionMs was true at local time positionAtMs (millis()).
    int32_t positionMs = 0;
    uint32_t positionAtMs = 0;
    int32_t positionUncertaintyMs = -1;   // PositionClock window, -1 when paused

    // Lyrics of the current track. `lyricsSerial` changes whenever `lyrics` does.
    LyricsStatus lyricsStatus = LyricsStatus::None;
    uint32_t lyricsSerial = 0;
    int32_t offsetMs = 0;     // > 0 = lyrics shown later (lyric time = position - offset)
    std::shared_ptr<const lyrics::Lyrics> lyrics;
    String lyricsSource, lyricsError;

    // Shown on the idle clock when a place is set. `weatherSerial` changes with it.
    weather::Now weather;
    uint32_t weatherSerial = 0;
    std::vector<HifiDevice> hifi;   // the players on the network, once looked for
    uint32_t hifiSerial = 0;
    String news;              // headlines, joined; empty = no feed set
    String newsProblem;       // why there are none, in words for whoever typed the feed
    uint32_t newsSerial = 0;

    bool playing() const { return state == "playing"; }
    // Position extrapolated to `now` (millis()), clamped to the track duration.
    int32_t positionAt(uint32_t now) const;
};

void begin();                // starts the network task
String hostName();           // "tft-panel-xxxx" (mDNS: tft-panel-xxxx.local, its web page)
// Ask for the lyrics of what is playing again, without waiting for the next track: the
// lyrics server was just changed, and a panel that answers "no lyrics source" until the
// song ends looks broken to the person who just told it where to look.
void relookupLyrics();
String macAddress();         // "94:a9:90:xx:xx:xx", the one identity that never changes
String displayName();        // "TFT Panel f068", what a person calls this one
uint32_t version();          // bumps on every snapshot change (cheap to poll)
Snapshot snapshot();         // copy under the lock

void openPortal();           // start the setup portal even with Wi-Fi configured
void requestScan();          // scan for Wi-Fi networks now (result in Snapshot::networks)
void reconnect();            // re-read settings (Wi-Fi, companion, zone) and start over
void pause(bool on);         // hold all network calls (used while dumping a screenshot)

// User commands, queued to the net task (never blocks the UI). Always sent with the
// followed zone_id; never POST /api/roon/active-zone (global to the companion).
void control(const char *action);   // "playpause" | "next" | "previous" | "play" | "pause"
void volumeStep(int direction, const char *outputId = nullptr);   // +1 / -1, one step in each output's own scale: every output of the zone, or one
void selectZone(const String &zoneId);   // pin a zone; empty = follow the playing zone
// A zone of Snapshot::otherZones: the panel moves to that side and follows it (source_choice.h).
void selectOtherZone(const String &zoneId);
void volumeSet(float value, const char *outputId = nullptr);      // absolute, on one output (default: the zone's first with a slider)
void mute(bool on, const char *outputId = nullptr);               // every output of the zone, or one
// Sleep timer: pause the followed zone in `minutes` (0 = cancel), at once or once the song playing
// then ends; the volume eases down over the last 30 s and comes back after the pause.
void sleepTimer(uint32_t minutes, bool finishSong);
void sleepExtend(uint32_t minutes);   // more time on the running timer (undoes a fade under way)
void sleepFinishSong(bool on);        // the running timer lets the song finish, or not
void wakeNow();                       // ring the wake-up at once (console `wake now`)
void wakeStop();                      // stop a wake-up ringing: pause, the usual volume back
// Saves the current track's lyrics offset in the companion (> 0 = lyrics later).
void setOffset(int32_t ms);
void seek(int32_t ms);   // absolute position in the followed zone; the clock shows it at once
// Zone grouping (HAS_GROUPING boards, either source): adds zone `zoneId` to `hostId` (the
// followed zone, as the picker showed it), or with an empty `hostId` splits group `zoneId` back into
// its zones. The outputs are read from the zone list when the command runs.
void groupZone(const String &zoneId, const String &hostId = String());
// "Play here" (HAS_GROUPING boards, either source): moves what zone `fromId` plays (the followed
// zone, as the picker showed it) to zone `toId`, and the panel follows the music there (a pin
// moves with it).
void transferZone(const String &fromId, const String &toId);

// Hi-fi power (src/net/hifi.h): a HEOS player and the amplifier wired to it, switched together.
void hifiPower(const String &device, bool on);
void hifiWatch(bool on);   // the zone list is open: keep the players' power fresh in the snapshot
void hifiScan();           // look for players on the network again

// Library (HAS_LIBRARY boards): Open/Close (thumbnails only load while open), Search `text`,
// Browse (Roon's root), Drill/Actions/Action on item `index`, Back, More (next page), CloseActions.
void library(LibOp op, int index = -1, const String &text = String());

// Queue (HAS_QUEUE boards): Open/Close (refreshed and thumbnails loaded only while open),
// Play = play the followed zone's queue from the item whose queue_item_id is `itemId`. The id, not a
// row number: the queue may have moved on between the drawing and the tap.
void queue(QueueOp op, uint32_t itemId = 0);

}  // namespace net
