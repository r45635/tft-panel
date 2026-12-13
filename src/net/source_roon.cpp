#include "source_roon.h"

#if defined(SOURCE_ROON)

#include <WiFi.h>
#include <esp_heap_caps.h>
#include <tftcore/arduino_io.h>

#include "../app/cover.h"
#include "lyrics_source.h"
#include "queue_parse.h"
#include "zone_group.h"
#include "settings.h"
#include "version.h"

namespace net {

using namespace internal;

namespace {

// The one client, with its transport. All of it lives on the net task.
tftcore::arduino::TcpStream g_stream;
tftcore::arduino::Udp g_udp;
tftcore::arduino::MillisClock g_clock;
tftcore::arduino::PsramAlloc g_alloc;   // internal RAM is what the Wi-Fi stack needs
tftcore::Client g_client(g_stream, g_udp, g_clock, g_alloc);

// What the user sees in the server's extension list. The suffix is this panel's own, so two
// panels on one server are told apart.
String g_displayName;

// ArduinoJson documents of this file allocate in PSRAM like every other one in net/.
String serialise(JsonDocument &doc) {
    String out;
    serializeJson(doc, out);
    return out;
}

// Percent-encodes a query value: track and artist names carry spaces, accents and punctuation.
String urlEncode(const String &in) {
    static const char *DIGITS = "0123456789ABCDEF";
    String out;
    out.reserve(in.length() + 16);
    for (unsigned i = 0; i < in.length(); i++) {
        uint8_t c = (uint8_t)in[i];
        if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') out += (char)c;
        else {
            out += '%';
            out += DIGITS[c >> 4];
            out += DIGITS[c & 0x0f];
        }
    }
    return out;
}

// A zone's outputs in the snapshot's terms.
std::vector<OutputInfo> outputsOf(const tftcore::Zone &z) {
    std::vector<OutputInfo> out;
    for (const tftcore::Output &o : z.outputs) {
        OutputInfo oi;
        oi.id = o.id.c_str();
        oi.name = o.name.c_str();
        if (o.volume.present) {
            oi.volumeType = o.volume.type.c_str();
            oi.value = o.volume.value;
            oi.min = o.volume.min;
            oi.max = o.volume.max;
            oi.step = o.volume.step;
            oi.muted = o.volume.muted;
        }
        out.push_back(std::move(oi));
    }
    return out;
}

}  // namespace

void DirectSource::begin() {
    if (started_) return;
    started_ = true;

    g_displayName = String("TFT Panel ") + net::hostName().substring(10);   // the xxxx suffix
    static tftcore::ExtensionInfo info;
    static String name = g_displayName;
    info.extensionId = "com.textfromtrack.panel";
    info.displayName = name.c_str();
    info.displayVersion = FW_VERSION;
    info.publisher = "TextFromTrack";
    info.email = "support@textfromtrack.com";
    info.website = "https://r45635.github.io/tft-panel/";

    settings::Settings st = settings::get();
    if (st.serverToken.length()) g_client.setToken(st.serverId.c_str(), st.serverToken.c_str());
    if (st.serverHost.length()) {
        int colon = st.serverHost.lastIndexOf(':');
        String host = colon > 0 ? st.serverHost.substring(0, colon) : st.serverHost;
        uint16_t port = colon > 0 ? (uint16_t)st.serverHost.substring(colon + 1).toInt() : 0;
        g_client.setServer(host.c_str(), port);
    }
    g_client.onZones(onZones, this);
    g_client.onToken(onToken, this);
    g_client.onState(onState, this);
    if (board::HAS_QUEUE) g_client.onQueue(onQueue, this);
    g_client.begin(info);
}

void DirectSource::reset() {
    g_client.disconnect();
    started_ = false;
    healthy_ = false;
    trackKey_ = "";
    begin();
}

bool DirectSource::ready() const { return g_client.subscribed(); }

bool DirectSource::connect(uint32_t) {
    begin();
    g_client.tick();
    return g_client.subscribed();
}

void DirectSource::pump() { g_client.tick(); }

bool DirectSource::serverFound() const {
    switch (g_client.state()) {
        case tftcore::State::Connecting:
        case tftcore::State::Registering:
        case tftcore::State::NeedsApproval:
        case tftcore::State::Paired:
            return true;
        default:
            return false;
    }
}

bool DirectSource::awaitingApproval() const { return g_client.state() == tftcore::State::NeedsApproval; }

void DirectSource::bringForward() {
    if (g_client.state() != tftcore::State::Paired) {
        onState(this, g_client.state(), "");
        return;
    }
    // No "Paired with" line on the way: the track goes on, so the phase stays Playing throughout.
    char url[80];
    snprintf(url, sizeof url, "http://%s:%u", g_client.serverHost(), (unsigned)g_client.serverHttpPort());
    publishServer(url);
    zoneSelectionChanged();
}

void DirectSource::zoneSelectionChanged() {
    // The zone list is already here: re-pick from it at once instead of waiting for a push.
    tftcore::ZoneDelta delta;
    delta.listChanged = true;
    publishEverything(g_client.zones(), delta);
}

// ---- What the server pushes ----

void DirectSource::onState(void *, tftcore::State state, const char *detail) {
    switch (state) {
        case tftcore::State::Discovering:
            setPhase(Phase::Discovering, "Looking for the music server on the network...");
            break;
        case tftcore::State::Connecting:
        case tftcore::State::Registering:
            setPhase(Phase::Discovering, String("Connecting to ") + g_client.serverName());
            break;
        case tftcore::State::NeedsApproval:
            setPhase(Phase::Pairing, String("Found the music server") +
                                                (*g_client.serverName() ? String(" \"") + g_client.serverName() + "\"" : String()) +
                                                ". One step left: in its Settings > Extensions, enable \"" +
                                                g_displayName + "\"");
            break;
        case tftcore::State::Paired: {
            char url[80];
            snprintf(url, sizeof url, "http://%s:%u", g_client.serverHost(), (unsigned)g_client.serverHttpPort());
            publishServer(url);
            setPhase(Phase::Idle, String("Paired with ") + g_client.serverName());
            break;
        }
        case tftcore::State::Failed:
            setPhase(Phase::CompanionError, String("Music server: ") + (detail && *detail ? detail : "connection lost"));
            break;
        default:
            break;
    }
}

void DirectSource::onToken(void *, const char *serverId, const char *token) {
    settings::setPairing(serverId, token);
    Serial.printf("[net] paired with %s, pairing saved\n", serverId);
}

std::shared_ptr<std::vector<ZoneInfo>> DirectSource::zoneList() const {
    if (g_client.state() != tftcore::State::Paired) return nullptr;
    auto list = std::make_shared<std::vector<ZoneInfo>>();
    for (const tftcore::Zone &z : g_client.zones().zones())
        list->push_back({z.id.c_str(), z.name.c_str(), z.state.c_str(), z.nowPlaying.present ? z.nowPlaying.title.c_str() : "",
                         z.nowPlaying.present ? z.nowPlaying.artist.c_str() : ""});
    return list;
}

void DirectSource::onZones(void *ctx, const tftcore::ZoneList &zones, const tftcore::ZoneDelta &delta) {
    static_cast<DirectSource *>(ctx)->publishEverything(zones, delta);
}

void DirectSource::publishEverything(const tftcore::ZoneList &zones, const tftcore::ZoneDelta &delta) {
    anyPlaying_ = false;
    for (const tftcore::Zone &z : zones.zones())
        if (z.state == "playing") anyPlaying_ = true;
    if (delta.full || delta.listChanged) {
        auto list = std::make_shared<std::vector<ZoneInfo>>();
        for (const tftcore::Zone &z : zones.zones()) {
            list->push_back({z.id.c_str(), z.name.c_str(), z.state.c_str(),
                             z.nowPlaying.present ? z.nowPlaying.title.c_str() : "",
                             z.nowPlaying.present ? z.nowPlaying.artist.c_str() : ""});
#if BOARD_HAS_GROUPING
            ZoneInfo &zi = list->back();
            zi.groupableKnown = true;
            std::vector<String> lists;   // tftcore::Output::canGroupWith is already space-separated
            for (const tftcore::Output &o : z.outputs) {
                zi.outputIds.push_back(o.id.c_str());
                lists.push_back(o.canGroupWith.c_str());
                if (z.outputs.size() > 1) zi.outputNames += String(zi.outputNames.length() ? " + " : "") + o.name.c_str();
            }
            zi.groupable = group::groupableByAll(lists);
#endif
        }
        if (!publishZones(list)) {
            setPhase(Phase::Idle, "The music server has no zone");
            return;
        }
        if (!healthy_) {   // Wi-Fi up, paired, and a zone list in hand: this image works
            healthy_ = true;
            markHealthy();
        }
    }

    String followed = followedZoneId();
    const tftcore::Zone *z = zones.find(followed.c_str());
    if (!z) return;
    if (!z->nowPlaying.present) {
        if (trackKey_.length()) trackKey_ = "";
        NowPlaying idle;
        idle.zoneId = followed;
        idle.canPlay = z->canPlay;
        idle.canPause = z->canPause;
        idle.canNext = z->canNext;
        idle.canPrevious = z->canPrevious;
        idle.outputs = outputsOf(*z);
        publishIdle(&idle);
        return;
    }

    NowPlaying np;
    np.zoneId = followed;
    np.state = z->state.c_str();
    np.title = z->nowPlaying.title.c_str();
    np.artist = z->nowPlaying.artist.c_str();
    np.album = z->nowPlaying.album.c_str();
    np.imageKey = z->nowPlaying.imageKey.c_str();
    np.durationMs = z->nowPlaying.lengthSec * 1000u;
    np.seekMs = z->nowPlaying.seekSec < 0 ? 0 : z->nowPlaying.seekSec * 1000;
    // The position arrives because it changed: the server pushed it as the second ticked over,
    // so it is that second at this instant, give or take its own timer and the local network.
    // (Polling the companion converges on the same instant, the hard way.)
    np.sampleAtMs = millis();
    np.quantumMs = 0;
    np.slackMs = 60;
    np.canPlay = z->canPlay;
    np.canPause = z->canPause;
    np.canNext = z->canNext;
    np.canPrevious = z->canPrevious;
    np.canSeek = z->canSeek;
    np.outputs = outputsOf(*z);
    trackKey_ = np.title + "\x1f" + np.artist;
    publishNowPlaying(std::move(np));
}

// ---- Queue and grouping ----

namespace {
// A refusal, followed by the server's own reply name.
HttpResult replyResult(const tftcore::Client::Reply &r) {
    if (r.ok) return {200, "", ""};
    return {-1, "", *r.name ? String("Roon refused it") + " (" + r.name + ")" : String("the music server did not answer")};
}
}  // namespace

void DirectSource::onQueue(void *ctx, const char *zoneOrOutputId, const tftcore::QueueList &) {
    DirectSource *self = static_cast<DirectSource *>(ctx);
    self->queueSerial_++;
    self->queueFor_ = zoneOrOutputId;   // whose queue the client now holds
}

HttpResult DirectSource::queue(const String &zoneId, QueueItems &out) {
    if constexpr (!board::HAS_QUEUE) return Source::queue(zoneId, out);
    uint32_t now = millis();
    if (strcmp(g_client.queueTarget(), zoneId.c_str())) {   // another zone: ask for its own queue
        if (!g_client.followQueue(zoneId.c_str(), 20)) return {503, "", "not connected to the music server yet"};
        queueAskedAt_ = now;
        return {202, "", ""};
    }
    // Only items the server sent for this very zone: until then the client may still hold the
    // previous zone's, and a tap would play one zone's item on another.
    if (g_client.queueSubscribed() && queueFor_ == zoneId) {
        q::fromCore(g_client.queue(), out);
        return {200, "", ""};
    }
    if (now - queueAskedAt_ < QUEUE_ANSWER_MS) return {202, "", ""};
    // Refused, or never answered: following the same zone again would change nothing, so let it
    // go and ask once more, and say so.
    g_client.followQueue("");
    g_client.followQueue(zoneId.c_str(), 20);
    queueAskedAt_ = now;
    return {504, "", "the music server did not answer"};
}

void DirectSource::queueClosed() {
    if (!board::HAS_QUEUE) return;
    g_client.followQueue("");   // the block goes back to PSRAM
    queueFor_ = "";
}

HttpResult DirectSource::playFromHere(const String &zoneId, uint32_t queueItemId) {
    if constexpr (!board::HAS_QUEUE) return Source::playFromHere(zoneId, queueItemId);
    return replyResult(g_client.playFromHere(zoneId.c_str(), queueItemId));
}

#if BOARD_HAS_GROUPING
HttpResult DirectSource::groupOutputs(const std::vector<String> &outputIds, bool group) {
    std::vector<const char *> ids;
    for (const String &id : outputIds) ids.push_back(id.c_str());
    return replyResult(group ? g_client.groupOutputs(ids.data(), ids.size())
                             : g_client.ungroupOutputs(ids.data(), ids.size()));
}

HttpResult DirectSource::transferZone(const String &fromId, const String &toId) {
    return replyResult(g_client.transferZone(fromId.c_str(), toId.c_str()));
}
#endif

// ---- Lyrics, from a server that has them ----

String DirectSource::whyNoLyrics() const { return lyricsrc::whyNoLyrics(); }
bool DirectSource::lyricsMayAppear() const { return lyricsrc::waitingForServer(); }

bool DirectSource::fetchLyrics(const String &) {
    String title, artist, album;
    uint32_t durationMs = 0;
    currentTrack(title, artist, album, &durationMs);
    return lyricsrc::lookup(title, artist, album, durationMs);
}

// ---- User commands ----

void DirectSource::command(const Command &c) {
    String zoneId = followedZoneId();
    std::vector<OutputInfo> outputs = followedOutputs();
    if (!ready() || !zoneId.length()) return;

    auto report = [&](const char *what, const tftcore::Client::Reply &r) {
        if (r.ok) return;
        HttpResult res;
        res.code = -1;
        res.message = *r.name ? r.name : r.error;
        commandFailed(what, res);
    };

    if (c.type == CmdType::Control) {
        tftcore::Client::Reply r = g_client.control(zoneId.c_str(), c.arg);
        if (r.ok) Serial.printf("[net] control %s ok\n", c.arg);
        else report((String("Control ") + c.arg).c_str(), r);
    } else if (c.type == CmdType::Seek) {
        report("Seek", g_client.seek(zoneId.c_str(), "absolute", (int32_t)(c.value / 1000)));
    } else if (c.type == CmdType::VolumeSet) {
        for (const OutputInfo &o : outputs) {
            if (!forOutput(c, o) || (o.volumeType != "number" && o.volumeType != "db")) continue;
            report(("Volume " + o.name).c_str(), g_client.changeVolume(o.id.c_str(), "absolute", c.value));
            break;   // one output: the named one, else the first with an absolute volume
        }
    } else if (c.type == CmdType::Mute) {
        for (const OutputInfo &o : outputs) {
            if (!forOutput(c, o) || !o.volumeType.length()) continue;
            report((String(c.direction ? "Mute " : "Unmute ") + o.name).c_str(),
                   g_client.mute(o.id.c_str(), c.direction != 0));
        }
    } else if (c.type == CmdType::Offset) {
        // Nothing to persist without the companion: the offset holds for this track only.
        publishOffset((int32_t)c.value);
    } else {
        int sent = 0;
        for (const OutputInfo &o : outputs) {
            if (!forOutput(c, o) || !o.volumeType.length()) continue;
            report(("Volume " + o.name).c_str(),
                   g_client.changeVolume(o.id.c_str(), "relative_step", (float)c.direction));
            sent++;
        }
        if (!sent) {
            HttpResult r;
            r.code = -1;
            r.message = "this zone has no volume control";
            commandFailed("Volume", r);
        }
    }
}

// ---- Music library ----

HttpResult DirectSource::call(bool load, JsonDocument &body, JsonDocument &resp) {
    HttpResult res;
    if (!ready()) {
        res.code = -1;
        res.message = "not connected to the music server";
        return res;
    }
    String text = serialise(body);
    tftcore::Client::Reply r = load ? g_client.browseLoad(text.c_str(), resp) : g_client.browse(text.c_str(), resp);
    if (r.ok) {
        res.code = 200;
        return res;
    }
    // The library tells a stale item_key apart by the 502 the companion returns for it.
    res.code = *r.name && strcmp(r.name, "InvalidRequest") == 0 ? 502 : -1;
    res.message = *r.name ? r.name : r.error;
    return res;
}

HttpResult DirectSource::browse(JsonDocument &body, JsonDocument &resp) { return call(false, body, resp); }
HttpResult DirectSource::browseLoad(JsonDocument &body, JsonDocument &resp) { return call(true, body, resp); }

String DirectSource::imageUrl(const String &imageKey, int px) const {
    char url[200];
    if (!g_client.imageUrl(imageKey.c_str(), px, px, url, sizeof url)) return String();
    return String(url);
}

}  // namespace net

#endif  // SOURCE_ROON
