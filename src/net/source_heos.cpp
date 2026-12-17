#include "source_heos.h"
#include "../app/i18n.h"

#if defined(SOURCE_HEOS)

#include <WiFi.h>

#include "hifi.h"
#include "lyrics_source.h"
#include "settings.h"

namespace net {

using namespace internal;

namespace {

constexpr uint32_t DISCOVERY_PERIOD_MS = 5000;
constexpr uint32_t AUTO_PROBE_MS = 30000;        // behind another source: a player that does not answer costs 3 s
constexpr uint32_t ZONES_PERIOD_MS = 10000;      // every player's state, in case an event was missed
constexpr uint32_t NOW_PLAYING_PERIOD_MS = 1000; // publish the followed player from what is known
constexpr uint32_t FOLLOWED_ASK_MS = 5000;       // ...and ask it again this often
constexpr uint32_t HEARTBEAT_MS = 30000;         // a player drops a silent socket after a while
// A track just learnt: wait this long for its length. A change the player announces brings
// its progress (position 0, length) in the same instant; a track found at start brings it with
// the next progress event, which a DNP-2000NE sends every 5 s (2026-12-14). A paused player sends
// none: after this, the track shows without its length, and gets it when the music resumes.
constexpr uint32_t LENGTH_WAIT_MS = 6000;
// A new length came with the old title: how long to wait for the new title before showing what is
// known anyway (the same song again, a stream that changes its length).
constexpr uint32_t STALE_TITLE_MS = 4000;
constexpr size_t MAX_LINE = 16 * 1024;           // get_players with a house full of players
constexpr int VOLUME_STEP = 3;                   // percent per press on the panel's - and +

// "http://192.168.2.50:1255" -> "192.168.2.50"
String hostOf(const String &url) {
    int a = url.indexOf("://");
    String rest = a < 0 ? url : url.substring(a + 3);
    int colon = rest.indexOf(':');
    int slash = rest.indexOf('/');
    int end = colon >= 0 ? colon : slash >= 0 ? slash : (int)rest.length();
    return rest.substring(0, end);
}

}  // namespace

// ---- Socket ----

void HeosSource::reset() {
    dropConnection(nullptr);
    players_.clear();
    playersDirty_ = true;
    lastDiscoveryAt_ = 0;
}

void HeosSource::dropConnection(const char *why) {
    if (connected_ && why) Serial.printf("[heos] connection lost: %s\n", why);
    sock_.stop();
    connected_ = false;
    lineBuf_ = "";
    lastZonesAt_ = 0;
    for (PlayerState &p : players_) p.state = "";   // not known any more
}

bool HeosSource::connect(uint32_t now) {
    if (lastDiscoveryAt_ && now - lastDiscoveryAt_ < DISCOVERY_PERIOD_MS) return false;
    lastDiscoveryAt_ = now ? now : 1;
    if (WiFi.status() != WL_CONNECTED) return false;

    ensureMdns();
    setPhase(Phase::Discovering, tr(Str::HeosLooking));
    String announced;
    String url = mdnsServiceUrl("heos-audio", "tcp", &announced);
    if (!url.length()) {
        setPhase(Phase::Discovering, tr(Str::HeosNone));
        return false;
    }
    return open(hostOf(url), announced);
}

bool HeosSource::connectTo(const String &ip, const String &name, uint32_t now) {
    if (lastDiscoveryAt_ && now - lastDiscoveryAt_ < AUTO_PROBE_MS) return false;
    lastDiscoveryAt_ = now ? now : 1;
    if (WiFi.status() != WL_CONNECTED || !ip.length()) return false;
    return open(ip, name);
}

// The socket to the player at `ip`, the events switched on. Any player serves the whole house.
bool HeosSource::open(const String &ip, const String &announced) {
    if (!sock_.connect(ip.c_str(), heos::CLI_PORT, 3000)) {
        setPhase(Phase::CompanionError, i18n::fmt(Str::HeosRefuses, ip.c_str()));
        return false;
    }
    sock_.setNoDelay(true);
    connected_ = true;
    lineBuf_ = "";
    host_ = announced.length() ? announced : ip;
    Serial.printf("[heos] connected to %s (%s)\n", host_.c_str(), ip.c_str());

    JsonDocument doc(psram());
    heos::Reply r;
    if (!request(heos::command("system/register_for_change_events", "enable=on"), doc, r)) {
        dropConnection("no answer to register_for_change_events");
        setPhase(Phase::CompanionError, i18n::fmt(Str::HeosNoAnswer, ip.c_str()));
        return false;
    }
    publishServer(host_);
    playersDirty_ = true;
    lastZonesAt_ = 0;
    lastHeartbeatAt_ = millis();
    return true;
}

void HeosSource::bringForward() {
    publishServer(host_);
    lastZonesAt_ = 0;        // the players as zones, at once
    followedDirty_ = true;   // and the one that plays
}

bool HeosSource::isServers(const PlayerState &p) const {
    return p.mediaKnown && heos::fromServer(p.media, serverTracks_);
}

bool HeosSource::counts(const PlayerState &p) const {
    return !isServers(p) && (inputsCount_ || !(p.mediaKnown && heos::isInput(p.media)));
}

// Every player as a zone, with what it plays and from where; the server's own streams left out
// (they are its zones already), the inputs last, so following "the one that plays" takes music
// before the TV.
std::shared_ptr<std::vector<ZoneInfo>> HeosSource::zoneList() const {
    if (!connected_ || players_.empty()) return nullptr;
    auto zones = std::make_shared<std::vector<ZoneInfo>>();
    for (int inputs = 0; inputs < 2; inputs++)
        for (const PlayerState &p : players_) {
            if (isServers(p) || (p.mediaKnown && heos::isInput(p.media)) != (inputs == 1)) continue;
            bool loaded = p.media.present() && p.state != "stop";
            zones->push_back({heos::pidText(p.info.pid), p.info.name, heos::panelState(p.state),
                              loaded ? p.media.title : String(), loaded ? p.media.artist : String()});
            if (loaded) zones->back().via = heos::via(p.media);
#if BOARD_HAS_GROUPING
            zones->back().outputIds.push_back(heos::pidText(p.info.pid));
#endif
        }
    return zones;
}

bool HeosSource::playUrl(heos::Pid pid, const String &url) {
    JsonDocument doc(psram());
    heos::Reply r;
    // A stream takes the player a moment to open: its answer may come after a few seconds.
    bool ok = request(heos::playStream(pid, url), doc, r, 10000);
    PlayerState *p = find(pid);
    Serial.printf("[heos] radio on %s: %s\n", p ? p->info.name.c_str() : heos::pidText(pid).c_str(),
                  ok ? "playing" : r.message.length() ? r.message.c_str() : "no answer");
    if (ok && p) {
        p->mediaKnown = false;   // what it plays now: ask again
        followedDirty_ = true;
        lastZonesAt_ = 0;
    }
    return ok;
}

String HeosSource::zoneIdNamed(const String &name) const {
    for (const PlayerState &p : players_)
        if (hifi::sameName(p.info.name, name)) return heos::pidText(p.info.pid);
    return String();
}

bool HeosSource::zonePlaying(const String &zoneId) const {
    if (!connected_) return false;
    for (const PlayerState &p : players_)
        if (heos::pidText(p.info.pid) == zoneId) return p.state == "play" && counts(p);
    return false;
}

bool HeosSource::anyZonePlaying() const {
    if (!connected_) return false;
    for (const PlayerState &p : players_)
        if (p.state == "play" && counts(p)) return true;
    return false;
}

// Reads one "\r\n"-terminated line into `line`, waiting at most `timeoutMs` (0 = what is there).
bool HeosSource::readLine(String &line, uint32_t timeoutMs) {
    uint32_t start = millis();
    for (;;) {
        while (sock_.available()) {
            char c = (char)sock_.read();
            if (c == '\n') {
                if (lineBuf_.endsWith("\r")) lineBuf_.remove(lineBuf_.length() - 1);
                line = lineBuf_;
                lineBuf_ = "";
                if (line.length()) return true;
                continue;
            }
            if (lineBuf_.length() < MAX_LINE) lineBuf_ += c;
        }
        if (!sock_.connected()) {
            dropConnection("socket closed");
            return false;
        }
        if (!timeoutMs || millis() - start >= timeoutMs) return false;
        delay(5);
    }
}

bool HeosSource::request(const String &line, JsonDocument &doc, heos::Reply &r, uint32_t timeoutMs) {
    if (!connected_) return false;
    // The command's own name, to match its answer: "heos://player/get_players?pid=1\r\n" -> "player/get_players"
    int q = line.indexOf('?');
    int end = q >= 0 ? q : line.indexOf("\r\n");
    String name = line.substring(7, end < 0 ? line.length() : end);
    if (sock_.print(line) != line.length()) {
        dropConnection("write failed");
        return false;
    }
    uint32_t deadline = millis() + timeoutMs;
    String answer;
    while ((int32_t)(deadline - millis()) > 0) {
        if (!readLine(answer, deadline - millis())) return false;
        doc.clear();
        if (deserializeJson(doc, answer)) {
            Serial.printf("[heos] unreadable line (%u bytes)\n", answer.length());
            continue;
        }
        r = heos::reply(doc.as<JsonVariantConst>());
        if (r.isEvent()) {
            handleEvent(r);
            continue;
        }
        if (r.command != name || r.pending) continue;
        return r.success;
    }
    Serial.printf("[heos] %s: no answer in %u ms\n", name.c_str(), (unsigned)timeoutMs);
    return false;
}

// Events arrive on their own: read what is there, every loop.
void HeosSource::pump() {
    if (!connected_) return;
    String line;
    JsonDocument doc(psram());
    while (readLine(line, 0)) {
        doc.clear();
        if (deserializeJson(doc, line)) continue;
        heos::Reply r = heos::reply(doc.as<JsonVariantConst>());
        if (r.isEvent()) handleEvent(r);
    }
    uint32_t now = millis();
    if (connected_ && now - lastHeartbeatAt_ >= HEARTBEAT_MS) {
        lastHeartbeatAt_ = now;
        heos::Reply r;
        if (!request(heos::command("system/heart_beat"), doc, r, 3000)) dropConnection("no heartbeat");
    }
}

HeosSource::PlayerState *HeosSource::find(heos::Pid pid) {
    for (PlayerState &p : players_)
        if (p.info.pid == pid) return &p;
    return nullptr;
}

// The track changed (announced, or a new length): the title held is the old one, and the player
// may still answer it for a few seconds whichever came first (2026-12-15, both orders seen on
// the CrowPanel). publishPlayer() waits for another title, STALE_TITLE_MS at most.
void HeosSource::holdTitle(PlayerState &p) {
    if (p.staleSince || !p.media.title.length()) return;   // already held: keep the first one
    p.staleTitle = p.media.title;
    p.staleSince = millis() ? millis() : 1;
}

HeosSource::PlayerState *HeosSource::followed() {
    String id = followedZoneId();
    return id.length() ? find(heos::pidFrom(id)) : nullptr;
}

void HeosSource::handleEvent(const heos::Reply &r) {
    const String &m = r.message;
    heos::Pid pid = heos::pidFrom(heos::messageValue(m, "pid"));
    PlayerState *p = find(pid);
    if (r.command == "event/players_changed") {
        playersDirty_ = true;
        lastZonesAt_ = 0;
    } else if (!p) {
        return;
    } else if (r.command == "event/player_state_changed") {
        String state = heos::messageValue(m, "state");
        if (state != p->state) {
            if (state == "play") p->positionAt = millis();   // goes on from where it stood
            p->state = state;
            followedDirty_ = true;
            lastZonesAt_ = 0;   // the zone list carries the state: a playing zone may now be followed
        }
    } else if (r.command == "event/player_now_playing_changed") {
        holdTitle(*p);
        p->mediaKnown = false;
        // The new track's first progress (position 0, its length) may have come just before this
        // event rather than just after: keep it, or the length waits for the next one, 5 s on.
        bool fresh = p->hasProgress && millis() - p->positionAt < 1500 && p->positionMs < 2000;
        if (!fresh) p->hasProgress = false;
        p->mediaChangedAt = millis() ? millis() : 1;
        followedDirty_ = true;
    } else if (r.command == "event/player_now_playing_progress") {
        heos::Progress pr;
        if (heos::progress(m, pr)) {
            // Another length means another track, even before player_now_playing_changed says so
            // (it can come second), and the player still answers the old title for a moment: so
            // the old title is not published with the new length until it changes (CrowPanel,
            // 2026-12-15: "De Palmas (186 s)", then Balavoine's 186 s song).
            if (pr.durationMs && p->durationMs && pr.durationMs != p->durationMs) {
                holdTitle(*p);
                p->mediaKnown = false;
            }
            p->positionMs = pr.positionMs;
            if (pr.durationMs) p->durationMs = pr.durationMs;
            p->positionAt = millis();
            p->hasProgress = true;
            followedDirty_ = true;
        }
    } else if (r.command == "event/player_volume_changed") {
        String level = heos::messageValue(m, "level");
        if (level.length()) p->volume = level.toInt();
        p->muted = heos::messageValue(m, "mute") == "on";
        followedDirty_ = true;
    } else if (r.command == "event/player_playback_error") {
        String err = heos::messageValue(m, "error");
        Serial.printf("[heos] %s: playback error: %s\n", p->info.name.c_str(), err.c_str());
        setPhase(Phase::CompanionError, p->info.name + ": " + err);
    }
}

// ---- Zones ----

bool HeosSource::zonesDue(uint32_t now) const {
    return connected_ && (!lastZonesAt_ || now - lastZonesAt_ >= ZONES_PERIOD_MS);
}

// The player's state, volume and, when asked, its track. false when it did not answer.
bool HeosSource::refreshPlayer(PlayerState &p, bool withMedia) {
    JsonDocument doc(psram());
    heos::Reply r;
    if (!request(heos::playerCommand("player/get_play_state", p.info.pid), doc, r)) return false;
    String state = heos::messageValue(r.message, "state");
    if (state != p.state && state == "play") p.positionAt = millis();
    p.state = state;
    if (withMedia) {
        if (!request(heos::playerCommand("player/get_now_playing_media", p.info.pid), doc, r)) return false;
        heos::Media m = heos::media(doc["payload"]);
        bool changed = m.title != p.media.title || m.artist != p.media.artist || m.album != p.media.album;
        if (changed && p.mediaKnown) {   // seen through a poll, not an event: the length is stale too
            p.hasProgress = false;
            p.mediaChangedAt = millis() ? millis() : 1;
        }
        if (!p.mediaKnown) p.mediaChangedAt = millis() ? millis() : 1;   // first seen: its length is coming
        p.media = m;
        p.mediaKnown = true;
        if (request(heos::playerCommand("player/get_volume", p.info.pid), doc, r))
            p.volume = heos::messageValue(r.message, "level").toInt();
        if (request(heos::playerCommand("player/get_mute", p.info.pid), doc, r))
            p.muted = heos::messageValue(r.message, "state") == "on";
    }
    return true;
}

bool HeosSource::refreshZones() {
    lastZonesAt_ = millis() ? millis() : 1;
    if (!connected_) return false;
    JsonDocument doc(psram());
    heos::Reply r;
    if (playersDirty_) {
        if (!request(heos::command("player/get_players"), doc, r)) {
            setPhase(Phase::CompanionError, tr(Str::HeosNoList));
            return false;
        }
        std::vector<heos::Player> list = heos::players(doc["payload"]);
        std::vector<PlayerState> kept;
        for (const heos::Player &pl : list) {
            PlayerState *old = find(pl.pid);
            PlayerState s;
            if (old) s = *old;
            s.info = pl;
            kept.push_back(std::move(s));
        }
        players_ = std::move(kept);
        playersDirty_ = false;
        Serial.printf("[heos] %u player(s)\n", (unsigned)players_.size());
    }
    if (players_.empty()) {
        setPhase(Phase::Idle, tr(Str::HeosNoPlayer));
        return false;
    }
    String followedId = followedZoneId();
    for (PlayerState &p : players_) {
        bool mine = heos::pidText(p.info.pid) == followedId;
        if (!refreshPlayer(p, !p.mediaKnown || mine)) {
            if (!connected_) return false;
            Serial.printf("[heos] %s did not answer\n", p.info.name.c_str());
        }
    }
    if (!publishZones(zoneList())) {
        setPhase(Phase::Idle, tr(Str::HeosNothing));
        return false;
    }
    followedDirty_ = true;
    return true;
}

// ---- Now playing ----

bool HeosSource::nowPlayingDue(uint32_t now) const {
    return connected_ && (followedDirty_ || !lastNowPlayingAt_ || now - lastNowPlayingAt_ >= NOW_PLAYING_PERIOD_MS);
}

void HeosSource::pollNowPlaying() {
    uint32_t now = millis();
    lastNowPlayingAt_ = now ? now : 1;
    followedDirty_ = false;
    PlayerState *p = followed();
    if (!p) return;
    if (!p->mediaKnown || p->staleSince || !lastFollowedAskAt_ || now - lastFollowedAskAt_ >= FOLLOWED_ASK_MS) {
        lastFollowedAskAt_ = now ? now : 1;
        if (!refreshPlayer(*p, true)) return;
    }
    publishPlayer(*p);
}

void HeosSource::publishPlayer(PlayerState &p) {
    uint32_t now = millis();
    if (!p.mediaKnown) return;   // the track changed and has not been read again yet
    if (p.staleSince) {          // a new length, still the old title: give the title time to follow
        if (p.media.title == p.staleTitle && now - p.staleSince < STALE_TITLE_MS) return;
        p.staleSince = 0;
        p.staleTitle = "";
    }
    if (!p.media.present() || p.state == "stop") {
        // Still the player's volume: a wake-up waits for the outputs of the zone it rings, and a
        // HEOS player is stopped at that hour (2026-12-16: the wake-up gave up, "did not answer").
        NowPlaying idle;
        idle.zoneId = heos::pidText(p.info.pid);
        idle.canPlay = p.media.present();
        idle.outputs.push_back(outputOf(p));
        publishIdle(&idle);
        return;
    }
    // A new track: its length arrives with the first progress event, a moment after its title.
    // The net task keys a track on its length too, so wait for it rather than publish twice.
    if (!p.hasProgress && p.mediaChangedAt && now - p.mediaChangedAt < LENGTH_WAIT_MS) return;
    NowPlaying np;
    np.zoneId = heos::pidText(p.info.pid);
    np.state = heos::panelState(p.state);
    np.title = p.media.title;
    np.artist = p.media.artist;
    np.album = p.media.album;
    np.imageKey = p.media.imageUrl;
    np.durationMs = p.durationMs;
    np.seekMs = (int32_t)p.positionMs;
    np.sampleAtMs = p.positionAt ? p.positionAt : now;
    // The player pushes its position every 5 s, in whole seconds (a DNP-2000NE, 2026-12-14):
    // the second it names had just begun, give or take the event's way out and, after a pause,
    // how old the sample is.
    np.quantumMs = 1000;
    np.slackMs = p.hasProgress ? 200 : 1500;
    np.canPlay = p.state != "play";
    np.canPause = p.state == "play";
    // `type` says "station" for a Spotify song too (seen 2026-12-14): the player, not the type,
    // decides whether a skip works, and says so when it does not.
    np.canNext = true;
    np.canPrevious = true;
    np.canSeek = false;   // the CLI has no seek
    np.outputs.push_back(outputOf(p));
    publishNowPlaying(std::move(np));
}

// A player is its own one output, its volume on 0-100.
OutputInfo HeosSource::outputOf(const PlayerState &p) {
    OutputInfo oi;
    oi.id = heos::pidText(p.info.pid);
    oi.name = p.info.name;
    if (p.volume >= 0) {
        oi.volumeType = "number";
        oi.value = (float)p.volume;
        oi.min = 0;
        oi.max = 100;
        oi.step = 1;
        oi.muted = p.muted;
    }
    return oi;
}

// ---- Lyrics: the ladder, as in direct mode ----

String HeosSource::whyNoLyrics() const { return lyricsrc::whyNoLyrics(); }
bool HeosSource::lyricsMayAppear() const { return lyricsrc::waitingForServer(); }

bool HeosSource::fetchLyrics(const String &) {
    PlayerState *p = followed();
    // An input (AUX, HDMI, Bluetooth: sid 1027) or a radio names no song: nothing to look up.
    if (p && (p->media.sid == 1027 || !p->media.artist.length())) {
        publishLyricsFailed(LyricsStatus::NotFound, "", false);
        return true;
    }
    String title, artist, album;
    uint32_t durationMs = 0;
    currentTrack(title, artist, album, &durationMs);
    return lyricsrc::lookup(title, artist, album, durationMs);
}

// ---- Commands ----

void HeosSource::command(const Command &c) {
    PlayerState *p = followed();
    if (!connected_ || !p) return;
    heos::Pid pid = p->info.pid;
    JsonDocument doc(psram());
    heos::Reply r;
    auto report = [&](const String &what, bool ok) {
        if (ok) return;
        HttpResult res;
        res.code = -1;
        res.message = heos::failureText(r);
        commandFailed(what, res);
    };
    auto mine = [&](const OutputInfo &o) { return forOutput(c, o); };
    OutputInfo out;
    out.id = heos::pidText(pid);

    if (c.type == CmdType::Control) {
        String a = c.arg;
        bool ok;
        if (a == "next") ok = request(heos::playerCommand("player/play_next", pid), doc, r);
        else if (a == "previous") ok = request(heos::playerCommand("player/play_previous", pid), doc, r);
        else {
            if (a == "playpause") a = p->state == "play" ? "pause" : "play";
            ok = request(heos::playerCommand("player/set_play_state", pid, "state=" + a), doc, r);
            if (ok) {
                if (a == "play" && p->state != "play") p->positionAt = millis();
                p->state = a;
            }
        }
        if (ok) Serial.printf("[heos] control %s ok\n", c.arg);
        report(i18n::fmt(Str::CmdControl, c.arg), ok);
    } else if (c.type == CmdType::Seek) {
        HttpResult res;
        res.code = -1;
        res.message = tr(Str::ErrHifiNoSeek);
        commandFailed(tr(Str::CmdSeek), res);
        return;
    } else if (c.type == CmdType::VolumeSet) {
        if (!mine(out)) return;
        int level = (int)(c.value + 0.5f);
        level = level < 0 ? 0 : level > 100 ? 100 : level;
        bool ok = request(heos::playerCommand("player/set_volume", pid, "level=" + String(level)), doc, r);
        if (ok) p->volume = level;
        report(i18n::fmt(Str::CmdVolumeOf, p->info.name.c_str()), ok);
    } else if (c.type == CmdType::Mute) {
        if (!mine(out)) return;
        bool ok = request(heos::playerCommand("player/set_mute", pid, c.direction ? "state=on" : "state=off"), doc, r);
        if (ok) p->muted = c.direction != 0;
        report(i18n::format(c.direction ? tr(Str::CmdMuteOf) : tr(Str::CmdUnmuteOf), p->info.name.c_str()), ok);
    } else if (c.type == CmdType::Offset) {
        publishOffset((int32_t)c.value);   // nothing to persist here: holds for this track
        return;
    } else if (c.type == CmdType::Volume) {
        if (!mine(out)) return;
        bool ok = request(heos::playerCommand(c.direction > 0 ? "player/volume_up" : "player/volume_down", pid,
                                              "step=" + String(VOLUME_STEP)), doc, r);
        if (ok && p->volume >= 0) {
            int v = p->volume + (c.direction > 0 ? VOLUME_STEP : -VOLUME_STEP);
            p->volume = v < 0 ? 0 : v > 100 ? 100 : v;
        }
        report(i18n::fmt(Str::CmdVolumeOf, p->info.name.c_str()), ok);
    } else {
        return;   // library, queue, grouping, sleep timer: not this source's
    }
    followedDirty_ = true;   // show the effect right away
}

String HeosSource::imageUrl(const String &imageKey, int) const {
#if defined(BOARD_CROWPANEL7)
    // A 640 px Spotify cover over HTTPS took 5-7 s on the S3 (2026-12-15); the P4 boards take
    // the full one in ~1.3 s and show it at 480 px.
    return heos::spotifyCover300(imageKey);
#else
    return imageKey;
#endif
}

}  // namespace net

#endif  // SOURCE_HEOS
