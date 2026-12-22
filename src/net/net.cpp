#include "net.h"
#include "../app/i18n.h"

#include <ArduinoJson.h>
#include <ESPmDNS.h>
#include <mdns.h>
#include <HTTPClient.h>
#include <NetworkClientSecure.h>
#include <WiFi.h>

#include <algorithm>
#include <esp_mac.h>
#include <esp_sntp.h>

#include "../board/board.h"
#include "../board/board_pins.h"
#include "coprocessor.h"
#include "library.h"
#include "queue.h"
#include "zone_group.h"
#include "zone_pick.h"
#include "sleep_timer.h"
#include "wake_alarm.h"
#include "net_internal.h"
#include "ota.h"
#include "portal.h"
#include "web_update.h"
#include "position_clock.h"
#include "settings.h"
#include "version.h"
#include "source.h"
#include "source_choice.h"
#include "lyrics_source.h"   // companionInfo(), for the auto line
#include "source_companion.h"
#include "source_heos.h"
#include "source_roon.h"
#include "news.h"
#include "lyrics_device.h"
#include "hifi.h"
#include "hifi_power.h"
#include "weather.h"

namespace net {
using namespace internal;

namespace {

// A hi-fi player picked by hand while the automatic choice follows the hi-fi. Not written to the
// settings as a pin: the pin belongs to the music server's zones, which the panel goes back to.
String g_wantedZone;

// ---- Timings ----
constexpr uint32_t WIFI_TIMEOUT_MS = 20000;        // one connection attempt
constexpr uint32_t WIFI_PORTAL_AFTER_MS = 60000;   // stored Wi-Fi failing that long → portal too
// Asking again for lyrics is the net task's policy, whichever source resolves them.
constexpr uint32_t LYRICS_RETRY_MS = 60000;        // "not found" may resolve later (new source)
constexpr int LYRICS_MAX_RETRIES = 3;

SemaphoreHandle_t g_lock = nullptr;
Snapshot g_snap;
volatile uint32_t g_version = 0;
volatile bool g_portalRequested = false;
volatile bool g_reconnectRequested = false;
volatile bool g_paused = false;

// Fields below are touched only by the net task.
String g_apSsid, g_apPass;
bool g_mdnsStarted = false;
uint32_t g_wifiAttemptAt = 0, g_wifiDownSince = 0;
uint8_t g_lastDisconnectReason = 0;
String g_trackKey;
String g_imageKey;          // cover currently shown (or attempted)
bool g_backdropWanted = true;
QueueHandle_t g_commands = nullptr;
volatile bool g_scanRequested = false;
uint32_t g_lastScanAt = 0;
// While the portal is open and the stored network does not answer, the station is held idle: each
// try sweeps every channel, which takes the AP off its own (a phone on it loses the page: "address
// not found") and makes the driver refuse scans ("sta is connecting"), so the page lists nothing.
// The portal's own scans say when the network is back; only then is it tried again.
bool g_staHeld = false;
bool g_savedHeard = false;   // the last scan heard the stored network
PositionClock g_clock;
uint32_t g_lyricsFetchedAt = 0;
int g_lyricsRetries = 0;
// Auto (source_choice.h) and nothing picked yet this boot: the sources' own "looking for..."
// lines would each name one of the two, so the chooser's line replaces them.
bool g_probing = false;
// A source asked something while the other one is in use: what it would publish is dropped.
bool g_quiet = false;

template <typename F>
void update(F &&fn) {
    xSemaphoreTake(g_lock, portMAX_DELAY);
    fn(g_snap);
    g_version = g_version + 1;
    xSemaphoreGive(g_lock);
}

}  // namespace

namespace internal {

void setPhase(Phase p, const String &status) {
    if (g_quiet || (g_probing && p == Phase::Discovering)) return;
    bool changed = false;
    xSemaphoreTake(g_lock, portMAX_DELAY);
    if (g_snap.phase != p || g_snap.status != status) {
        g_snap.phase = p;
        g_snap.status = status;
        g_version = g_version + 1;
        changed = true;
    }
    xSemaphoreGive(g_lock);
    if (changed) Serial.printf("[net] %s\n", status.c_str());
}

void publishServer(const String &url) {
    if (g_quiet) return;
    update([&](Snapshot &s) { s.companion = url; });
}

void markHealthy() { ota::markHealthy(); }

}  // namespace internal

namespace {

void openPortalNow() {
    if (portal::active()) return;
    portal::start(g_apSsid, g_apPass);
    update([](Snapshot &s) {
        s.portalActive = portal::active();
        s.apSsid = g_apSsid;
        s.apPass = g_apPass;
        s.apIp = WiFi.softAPIP().toString();
    });
}

void closePortal() {
    if (!portal::active()) return;
    portal::stop();
    update([](Snapshot &s) { s.portalActive = false; });
}

const char *disconnectReasonText(uint8_t r) {
    switch (r) {
        case WIFI_REASON_NO_AP_FOUND: return tr(Str::WifiNotFound);
        case WIFI_REASON_AUTH_FAIL:
        case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT:
        case WIFI_REASON_HANDSHAKE_TIMEOUT: return tr(Str::WifiWrongPass);
        case WIFI_REASON_ASSOC_FAIL: return tr(Str::WifiAssocRefused);
        case 0: return tr(Str::WifiTimeout);
        default: return WiFi.disconnectReasonName((wifi_err_reason_t)r);
    }
}

// ---- HTTP ----

// JSON documents in PSRAM: internal RAM is reserved for the Wi-Fi/lwIP stack.
}  // namespace

namespace internal {

struct PsramAllocator : ArduinoJson::Allocator {
    void *allocate(size_t n) override { return heap_caps_malloc(n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT); }
    void deallocate(void *p) override { heap_caps_free(p); }
    void *reallocate(void *p, size_t n) override {
        return heap_caps_realloc(p, n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    }
};
ArduinoJson::Allocator *psram() {
    static PsramAllocator a;
    return &a;
}

HttpResult getBytes(const String &url, uint8_t *&buf, size_t &len, size_t maxLen, uint32_t timeoutMs) {
    HttpResult r;
    buf = nullptr;
    len = 0;
    WiFiClient client;
    NetworkClientSecure secure;
    HTTPClient http;
    http.setConnectTimeout(3000);
    http.setTimeout(timeoutMs);
    http.useHTTP10(true);
    // A HEOS player hands over the cover's address on its service's CDN, which is https: the
    // same roots the update check trusts. The companion's token goes to plain LAN addresses only,
    // never to a stranger.
    bool https = url.startsWith("https://");
    if (https) secure.useBuiltinCACertBundle();
    if (!(https ? http.begin(secure, url) : http.begin(client, url))) {
        r.code = -100;
        r.message = "bad image URL";
        return r;
    }
    String token = https ? String() : settings::get().accessToken;
    if (token.length()) http.addHeader("Authorization", "Bearer " + token);
    r.code = http.GET();
    if (r.code != 200) {
        r.message = r.code < 0 ? HTTPClient::errorToString(r.code) : "HTTP " + String(r.code);
        http.end();
        return r;
    }
    int size = http.getSize();   // -1 when the server sends no Content-Length
    size_t cap = size > 0 ? (size_t)size : maxLen;
    if (cap > maxLen) {
        r.code = -102;
        r.message = "image too large (" + String(size) + " bytes)";
        http.end();
        return r;
    }
    buf = (uint8_t *)heap_caps_malloc(cap, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!buf) {
        r.code = -103;
        r.message = "out of memory";
        http.end();
        return r;
    }
    WiFiClient *stream = http.getStreamPtr();
    uint32_t deadline = millis() + timeoutMs;
    while (len < cap && millis() < deadline && (http.connected() || stream->available())) {
        int n = stream->read(buf + len, cap - len);
        if (n > 0) len += n;
        else delay(2);
    }
    http.end();
    if (size > 0 && len != (size_t)size) {
        r.code = -104;
        r.message = "image truncated (" + String((unsigned)len) + "/" + String(size) + " bytes)";
        heap_caps_free(buf);
        buf = nullptr;
    }
    return r;
}

// See net_internal.h: ESPmDNS only ever hands back the first IPv4 of an answer, and the first
// is not always one we can reach. Ask the IDF for the whole list and choose.
String mdnsServiceUrl(const char *service, const char *proto, String *hostOut, String *txtApi, String *txtVersion) {
    // 🪤 The IDF wants the leading underscores that ESPmDNS adds for you.
    String srv = service[0] == '_' ? String(service) : "_" + String(service);
    String prt = proto[0] == '_' ? String(proto) : "_" + String(proto);
    mdns_result_t *results = nullptr;
    if (mdns_query_ptr(srv.c_str(), prt.c_str(), 3000, 8, &results) != ESP_OK || !results) return String();

    const IPAddress own = WiFi.localIP();
    uint32_t bestAddr = 0;
    uint16_t bestPort = 0;
    int bestScore = 0;
    String bestHost, bestApi, bestVersion;
    for (mdns_result_t *r = results; r; r = r->next) {
        for (mdns_ip_addr_t *a = r->addr; a; a = a->next) {
            if (a->addr.type != MDNS_IP_PROTOCOL_V4) continue;
            IPAddress ip(a->addr.u_addr.ip4.addr);
            if ((uint32_t)ip == 0) continue;
            if (ip[0] == 169 && ip[1] == 254) {   // self-assigned: no route from this network
                Serial.printf("[net] mDNS: %s announces %s, which is not reachable here\n",
                              r->hostname ? r->hostname : "a service", ip.toString().c_str());
                continue;
            }
            const bool privateRange = ip[0] == 10 || (ip[0] == 192 && ip[1] == 168) ||
                                      (ip[0] == 172 && ip[1] >= 16 && ip[1] <= 31);
            const bool ourSubnet = ip[0] == own[0] && ip[1] == own[1] && ip[2] == own[2];
            int score = ourSubnet ? 3 : privateRange ? 2 : 1;
            if (score > bestScore) {
                bestScore = score;
                bestAddr = (uint32_t)ip;
                bestPort = r->port;
                bestHost = r->hostname ? r->hostname : "";
                bestApi = bestVersion = "";
                for (size_t t = 0; t < r->txt_count; t++) {
                    if (!r->txt[t].key || !r->txt[t].value) continue;
                    if (!strcmp(r->txt[t].key, "api")) bestApi = r->txt[t].value;
                    else if (!strcmp(r->txt[t].key, "version")) bestVersion = r->txt[t].value;
                }
            }
        }
    }
    mdns_query_results_free(results);
    if (!bestScore) return String();
    if (hostOut) *hostOut = bestHost;
    if (txtApi) *txtApi = bestApi;
    if (txtVersion) *txtVersion = bestVersion;
    return "http://" + IPAddress(bestAddr).toString() + ":" + String(bestPort);
}

String followedZoneId() {
    xSemaphoreTake(g_lock, portMAX_DELAY);
    String z = g_snap.zoneId;
    xSemaphoreGive(g_lock);
    return z;
}

void publishLibrary(std::shared_ptr<const LibraryPage> page) {
    update([&](Snapshot &s) {
        s.library = std::move(page);
        s.librarySerial++;
    });
}

void publishQueue(std::shared_ptr<const QueuePage> page) {
    update([&](Snapshot &s) {
        s.queue = std::move(page);
        s.queueSerial++;
    });
}

}  // namespace internal

namespace {

void setCover(cover::Cover c) {
    update([&](Snapshot &s) {
        s.bigCover = std::move(c.big);
        s.thumb = std::move(c.thumb);
        s.backdrop = std::move(c.backdrop);
        s.coverSerial++;
    });
}

// Fetches one cover URL and builds the pictures. false with `why` on failure.
bool loadCover(const String &url, bool withBig, cover::Cover &c, size_t &len, String &why) {
    uint8_t *jpeg = nullptr;
    len = 0;
    HttpResult r = getBytes(url, jpeg, len, 256 * 1024, 5000);
    if (r.code != 200 || !jpeg) {
        why = "not loaded: " + r.message;
        return false;
    }
    bool ok = cover::build(jpeg, len, withBig, COVER_THUMB_PX, settings::backdrop(), layout::SCREEN_W, layout::SCREEN_H, c, why);
    heap_caps_free(jpeg);
    if (!ok) why = "not usable: " + why;
    return ok;
}

// The cover is fetched and built (~1-1.5 s) by its own task, as soon as the track changes,
// while the net task goes on with the lyrics (which can take seconds). A request carries a
// generation: a cover finished after the track changed again is dropped.
struct CoverRequest {
    uint32_t gen;
    char bigUrl[224];     // both sizes are resolved before the request is queued: the cover task
    char thumbUrl[224];   // runs on another core and must not read the source's address
};
QueueHandle_t g_coverQueue = nullptr;
volatile uint32_t g_coverGen = 0;

// One fetch at the big size feeds the cover view, the thumbnail and the backdrop. If the big
// one fails (e.g. a progressive JPEG), the small one still gives thumbnail and backdrop.
void buildCover(const CoverRequest &rq) {
    uint32_t t0 = millis();
    cover::Cover c;
    size_t len = 0;
    String why;
    bool ok = loadCover(rq.bigUrl, true, c, len, why);
    if (!ok) {
        Serial.printf("[net] WARNING: big cover %s, trying the small one\n", why.c_str());
        ok = loadCover(rq.thumbUrl, false, c, len, why);
        if (!ok) Serial.printf("[net] WARNING: cover %s\n", why.c_str());
    }
    if (rq.gen != g_coverGen) return;   // the track changed meanwhile
    if (!ok) {
        setCover({});
        return;
    }
    Serial.printf("[net] cover ready (%u bytes JPEG, big %dx%d, thumb %dx%d, backdrop %s, %u ms)\n", (unsigned)len,
                  c.big ? c.big->w : 0, c.big ? c.big->h : 0, c.thumb->w, c.thumb->h, c.backdrop ? "yes" : "off",
                  (unsigned)(millis() - t0));
    setCover(std::move(c));
}

void coverTask(void *) {
    CoverRequest rq;
    for (;;)
        if (xQueueReceive(g_coverQueue, &rq, portMAX_DELAY) == pdTRUE) buildCover(rq);
}

// Net task: asks for the cover of `imageKey` (empty = no cover). The latest request wins. A
// different picture takes the old one down at once: a second of the previous album's cover
// beside the new title reads as the wrong cover, a second of nothing reads as loading
// (2026-12-15, a source hand-over whose 640 px cover took 1.3 s). The same picture asked again
// (the next track of the album, the backdrop setting) stays up.
void fetchCover(const String &imageKey) {
    bool changed = imageKey != g_imageKey;
    g_imageKey = imageKey;
    uint32_t gen = ++g_coverGen;
    if (!imageKey.length() || changed) setCover({});
    if (!imageKey.length()) return;
    String big = source().imageUrl(imageKey, COVER_BIG_PX);
    String thumb = source().imageUrl(imageKey, COVER_THUMB_PX);
    if (!big.length() || !thumb.length()) {
        setCover({});
        return;
    }
    CoverRequest rq{};
    rq.gen = gen;
    strlcpy(rq.bigUrl, big.c_str(), sizeof rq.bigUrl);
    strlcpy(rq.thumbUrl, thumb.c_str(), sizeof rq.thumbUrl);
    xQueueOverwrite(g_coverQueue, &rq);
}

}  // namespace

// The chip's base MAC from eFuse: valid before Wi-Fi starts, and on the P4 (whose Wi-Fi is
// a separate ESP32-C6) the same identity as on the S3, where it is also the station MAC.
void baseMac(uint8_t mac[6]) { esp_efuse_mac_get_default(mac); }

String macAddress() {
    uint8_t mac[6];
    baseMac(mac);
    char s[18];
    snprintf(s, sizeof s, "%02x:%02x:%02x:%02x:%02x:%02x", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    return s;
}

String displayName() {
    uint8_t mac[6];
    baseMac(mac);
    char s[20];
    snprintf(s, sizeof s, "TFT Panel %02x%02x", mac[4], mac[5]);
    return s;
}

String hostName() {
    uint8_t mac[6];
    baseMac(mac);
    char host[24];
    snprintf(host, sizeof host, "tft-panel-%02x%02x", mac[4], mac[5]);
    return host;
}

namespace {

// Our own name on the LAN (tft-panel-xxxx.local, also the update page) + companion lookup.
void startMdns() {
    if (g_mdnsStarted) return;
    String host = hostName();
    g_mdnsStarted = MDNS.begin(host.c_str());
    if (g_mdnsStarted) {
        MDNS.addService("http", "tcp", 80);
        MDNS.addServiceTxt("http", "tcp", "panel", displayName());
        MDNS.addServiceTxt("http", "tcp", "board", board::BOARD_NAME);
        MDNS.addServiceTxt("http", "tcp", "mac", macAddress());
        MDNS.addServiceTxt("http", "tcp", "version", FW_VERSION);
        Serial.printf("[net] this panel is %s.local (%s, %s)\n", host.c_str(), displayName().c_str(),
                      macAddress().c_str());
    }
    else Serial.println("[net] WARNING: mDNS responder failed to start");
}

}  // namespace

namespace internal {

void ensureMdns() { startMdns(); }

}  // namespace internal

namespace {

// ---- Now playing + lyrics ----

// Asks the source for the lyrics of what is playing. A source that has none says so and is
// never asked again for that track.
// Set from the console and the web page (other tasks), read by the net task.
volatile bool g_relookup = false;
// The last answer was "no source" and one may appear (a companion starting, a server typed):
// ask again once a minute, so the words show up without waiting for the next song.
bool g_waitingForServer = false;

void askLyrics(const String &zoneId) {
    if (!source().fetchLyrics(zoneId)) {
        String why = source().whyNoLyrics();
        g_waitingForServer = source().lyricsMayAppear();
        update([&why](Snapshot &s) {
            s.lyricsStatus = LyricsStatus::None;
            s.lyrics.reset();
            s.lyricsSerial++;
            s.lyricsSource = "";
            s.lyricsError = why;   // shown on the screen: a blank screen explains nothing
        });
        g_lyricsRetries = LYRICS_MAX_RETRIES;
    } else {
        g_waitingForServer = false;
    }
    g_lyricsFetchedAt = millis();
}

void clearTrack() {
    g_trackKey = "";
    if (g_imageKey.length()) fetchCover("");   // also drops a cover still being built
    update([](Snapshot &s) {
        s.state = "stopped";
        s.title = s.artist = s.album = "";
        s.durationMs = 0;
        s.positionMs = 0;
        s.lyricsStatus = LyricsStatus::None;
        s.lyrics.reset();
        s.lyricsSerial++;
        s.lyricsSource = s.lyricsError = "";
    });
}

}  // namespace

namespace internal {

// ---- What a source publishes ----

std::vector<OutputInfo> followedOutputs() {
    xSemaphoreTake(g_lock, portMAX_DELAY);
    std::vector<OutputInfo> o = g_snap.outputs;
    xSemaphoreGive(g_lock);
    return o;
}

void currentTrack(String &title, String &artist, String &album, uint32_t *durationMs) {
    xSemaphoreTake(g_lock, portMAX_DELAY);
    title = g_snap.title;
    artist = g_snap.artist;
    album = g_snap.album;
    if (durationMs) *durationMs = g_snap.durationMs;
    xSemaphoreGive(g_lock);
}

// Whose outputs and flags the snapshot holds (net task): the zone of the last now-playing.
String g_outputsZone;

// What the zone picker remembers between two lists (src/net/zone_pick.h).
pick::Memory g_pickMemory;

// Picks the zone to follow (src/net/zone_pick.h, host-tested) and publishes the list.
bool publishZones(std::shared_ptr<std::vector<ZoneInfo>> zones) {
    if (g_quiet) return true;
    if (!zones) return false;
    String pinned = settings::get().zoneId;
    String current = followedZoneId();
    auto outputsOf = [](const ZoneInfo &z) -> const std::vector<String> & {
#if BOARD_HAS_GROUPING
        return z.outputIds;
#else
        static const std::vector<String> none;   // no grouping: a zone never changes its id
        (void)z;
        return none;
#endif
    };
    // A hi-fi player picked by hand (g_wantedZone) is followed the way a pin is, without being
    // one: the music server's pin stays saved, and is not reported missing meanwhile.
    String pin = pinned;
    if (g_wantedZone.length()) {
        bool pinHere = false, wantedHere = false;
        for (const ZoneInfo &z : *zones) {
            if (pinned.length() && z.id == pinned) pinHere = true;
            if (z.id == g_wantedZone) wantedHere = true;
        }
        if (!pinHere && wantedHere) pin = g_wantedZone;
    }
    bool wasLooking = g_pickMemory.lostAt != 0;
    bool moving = g_pickMemory.movedAt != 0;   // "Play here": the pin follows the music
    pick::Choice c = pick::choose(*zones, pin, current, g_pickMemory, millis(), outputsOf);
    if (c.index < 0) return false;
    const ZoneInfo *chosen = &(*zones)[c.index];
    bool isPinned = c.pinned;
    if (c.newPin.length() && pin == pinned) {
        Serial.printf("[net] %s: now \"%s\"\n", moving ? "the pin follows the music" : "pinned zone regrouped",
                      chosen->name.c_str());
        settings::setZone(c.newPin);
        pinned = c.newPin;
    }
    if (g_pickMemory.lostAt && !wasLooking)
        Serial.println("[net] the followed zone vanished: looking for its outputs in the next lists");
    static String warnedPin;   // once per missing pin, not at every poll
    if (pinned.length() && !isPinned && !g_pickMemory.lostAt && warnedPin != pinned) {
        warnedPin = pinned;
        Serial.printf("[net] WARNING: pinned zone %s not found, following another zone\n", pinned.c_str());
    }

    String id = chosen->id, name = chosen->name;
    if (id != current) Serial.printf("[net] following zone \"%s\"%s\n", name.c_str(), isPinned ? " (pinned)" : "");
    update([&](Snapshot &s) {
        s.zoneId = id;
        s.zoneName = name;
        s.zonePinned = isPinned;
        s.zones = zones;
        s.zonesSerial++;
    });
    return true;
}

void publishIdle(const NowPlaying *zone) {
    if (g_quiet) return;
    if (g_trackKey.length()) clearTrack();
    String zoneName, followed;
    xSemaphoreTake(g_lock, portMAX_DELAY);
    zoneName = g_snap.zoneName;
    followed = g_snap.zoneId;
    xSemaphoreGive(g_lock);
    // The outputs and flags in the snapshot are the last now-playing's: another zone's once the
    // panel follows a different one, or once a group change renamed this one.
    bool foreign = zone ? true : g_outputsZone != followed;
    if (foreign) {
        update([&](Snapshot &s) {
            if (zone) s.outputs = zone->outputs;
            else s.outputs.clear();
            s.canPlay = zone && zone->canPlay;
            s.canPause = zone && zone->canPause;
            s.canNext = zone && zone->canNext;
            s.canPrevious = zone && zone->canPrevious;
            s.canSeek = false;
        });
        g_outputsZone = zone ? zone->zoneId : String();
    }
    setPhase(Phase::Idle, i18n::fmt(Str::StatusNothingPlaying, zoneName.c_str()));
}

// The position clock, the track change, the cover and the lyrics: the same for every source.
void publishNowPlaying(NowPlaying np) {
    if (g_quiet) return;
    String key = np.zoneId + "\x1f" + np.title + "\x1f" + np.artist + "\x1f" + np.album + "\x1f" +
                 String(np.durationMs);
    bool newTrack = key != g_trackKey;
    if (newTrack) g_clock.reset();
    g_outputsZone = np.zoneId;
    g_clock.observe(np.seekMs, np.sampleAtMs, np.state == "playing", np.slackMs, np.quantumMs);
    update([&](Snapshot &s) {
        s.positionMs = g_clock.positionAt(np.sampleAtMs);
        s.positionAtMs = np.sampleAtMs;
        s.positionUncertaintyMs = g_clock.uncertaintyMs();
        s.state = np.state;
        s.title = np.title;
        s.artist = np.artist;
        s.album = np.album;
        s.durationMs = np.durationMs;
        s.outputs = std::move(np.outputs);
        s.canPlay = np.canPlay;
        s.canPause = np.canPause;
        s.canNext = np.canNext;
        s.canPrevious = np.canPrevious;
        s.canSeek = np.canSeek;
        if (newTrack) {
            s.lyricsStatus = LyricsStatus::Loading;
            s.lyrics.reset();
            s.lyricsSerial++;
        }
    });
    setPhase(Phase::Playing, np.state == "playing" ? String(tr(Str::StatusPlaying))
                          : np.state == "paused" ? String(tr(Str::StatusPaused)) : np.state);

    if (newTrack) {
        g_trackKey = key;
        g_lyricsRetries = 0;
        Serial.printf("[net] track: %s - %s (%u s, %s)\n", np.artist.c_str(), np.title.c_str(),
                      (unsigned)(np.durationMs / 1000), np.state.c_str());
        // Cover first, in its own task: it shows in ~1 s while the lyrics are being resolved.
        g_backdropWanted = settings::backdrop();
        fetchCover(np.imageKey);
        askLyrics(np.zoneId);
    } else {
        if (np.imageKey != g_imageKey || settings::backdrop() != g_backdropWanted) {
            g_backdropWanted = settings::backdrop();
            fetchCover(np.imageKey);
        }
        if (g_relookup) {
            g_relookup = false;
            g_lyricsRetries = 0;
            askLyrics(np.zoneId);
            return;
        }
        LyricsStatus ls;
        xSemaphoreTake(g_lock, portMAX_DELAY);
        ls = g_snap.lyricsStatus;
        xSemaphoreGive(g_lock);
        if ((ls == LyricsStatus::NotFound || ls == LyricsStatus::Error) && g_lyricsRetries < LYRICS_MAX_RETRIES &&
            millis() - g_lyricsFetchedAt > LYRICS_RETRY_MS) {
            g_lyricsRetries++;
            askLyrics(np.zoneId);
        } else if (ls == LyricsStatus::None && g_waitingForServer && millis() - g_lyricsFetchedAt > LYRICS_RETRY_MS) {
            askLyrics(np.zoneId);   // one mDNS look a minute, until something answers
        }
    }
}

void publishLyricsLoading() {
    update([](Snapshot &s) { s.lyricsStatus = LyricsStatus::Loading; });
}

void publishLyrics(LyricsStatus st, std::shared_ptr<const lyrics::Lyrics> parsed, const String &source,
                   int32_t offsetMs) {
    update([&](Snapshot &s) {
        s.lyricsStatus = st;
        s.lyrics = parsed;
        s.lyricsSerial++;
        s.offsetMs = offsetMs;
        s.lyricsSource = source;
        s.lyricsError = "";
    });
}

void publishLyricsFailed(LyricsStatus st, const String &message, bool retry) {
    if (!retry) g_lyricsRetries = LYRICS_MAX_RETRIES;   // a new track or a re-lookup resets it
    update([&](Snapshot &s) {
        s.lyricsStatus = st;
        s.lyricsError = message;
    });
}

void publishOffset(int32_t offsetMs) {
    update([&](Snapshot &s) { s.offsetMs = offsetMs; });
}

void publishWeather(const weather::Now &w) {
    update([&](Snapshot &s) {
        s.weather = w;
        s.weatherSerial++;
    });
}

void publishHifi(std::vector<HifiDevice> players) {
    update([&](Snapshot &s) {
        s.hifi = std::move(players);
        s.hifiSerial++;
    });
}

void publishNews(const String &headlines, const String &problem) {
    update([&](Snapshot &s) {
        s.news = headlines;
        s.newsProblem = problem;
        s.newsSerial++;
    });
}

void commandFailed(const String &what, const HttpResult &r) {
    String msg = i18n::fmt(Str::CmdFailed, what.c_str(),
                           (r.message.length() ? r.message : "HTTP " + String(r.code)).c_str());
    Serial.printf("[net] %s\n", msg.c_str());
    update([&](Snapshot &s) {
        s.commandError = msg;
        s.commandErrorAt = millis();
    });
}

}  // namespace internal

namespace {

// After the automatic choice (further down): whether the hi-fi is followed by it, and a zone
// picked on the other side of the zone list.
bool hifiFollowedByAuto();
void pickOtherZone(const String &zoneId);
#if defined(SOURCE_HEOS)
bool onHeos();                                                  // the hi-fi is the source in use
bool heosPlayUrl(const String &zoneId, const String &url);      // the wake-up's radio on that player
String heosZoneNamed(const String &device);                     // a player as a zone id, "" if not heard
bool followBoxInstead(const String &serverZoneId);               // a silent server zone's box plays
void followPlayer(const String &zoneId);                        // `auto` moves to that player
#endif

// ---- User commands ----

#if BOARD_HAS_GROUPING
// `zoneId` is the zone to split, or "<host>\n<guest>" to join guest to host: the host the picker
// showed, not whichever zone is followed by now. The outputs come from the zone list as it is now.
void runGroup(const String &arg, bool join) {
    int nl = arg.indexOf('\n');
    String hostId = join && nl >= 0 ? arg.substring(0, nl) : String();
    String zoneId = join && nl >= 0 ? arg.substring(nl + 1) : arg;
    xSemaphoreTake(g_lock, portMAX_DELAY);
    auto zones = g_snap.zones;   // keeps the list alive while `host` and `target` point into it
    xSemaphoreGive(g_lock);
    const ZoneInfo *host = nullptr, *target = nullptr;
    if (zones)
        for (const ZoneInfo &z : *zones) {
            if (z.id == hostId) host = &z;
            if (z.id == zoneId) target = &z;
        }
    std::vector<String> ids;
    if (target) ids = join ? (host ? group::joinOutputs(host->outputIds, target->outputIds) : ids)
                           : group::splitOutputs(target->outputIds);
    if (ids.empty()) {   // a zone gone or regrouped since the picker was drawn
        internal::commandFailed(join ? tr(Str::CmdGroup) : tr(Str::Ungroup), {0, "", tr(Str::ErrZonesChanged)});
        return;
    }
    HttpResult r = source().groupOutputs(ids, join);
    if (r.code != 200) internal::commandFailed(join ? tr(Str::CmdGroup) : tr(Str::Ungroup), r);
}

// "<from>\n<to>": moves the music and follows it. The follow is set before the request, since a
// direct source delivers the server's zone pushes while it waits for the reply.
void runTransfer(const String &arg) {
    int nl = arg.indexOf('\n');
    String fromId = nl >= 0 ? arg.substring(0, nl) : String(), toId = nl >= 0 ? arg.substring(nl + 1) : String();
    if (!fromId.length() || !toId.length() || fromId == toId) return;
    pick::moved(g_pickMemory, toId, millis());
    HttpResult r = source().transferZone(fromId, toId);
    if (r.code == 200) {
        Serial.printf("[net] music moved from zone %s to %s\n", fromId.c_str(), toId.c_str());
        return;
    }
    pick::cancelMove(g_pickMemory);
    internal::commandFailed(tr(Str::CmdPlayHere), r);
}
#endif

// ---- Sleep timer (net task only) ----

sleeptimer::Timer g_sleep;
uint32_t g_sleepFrom = 0;   // when the span the header's ring empties over began
// The levels to go back to after the pause: one per output that has an absolute volume. Kept in
// flash too (settings::sleepLevels) from the first fade step until they are verified back, so a
// restart mid-fade still restores them - the next play must not start at a whisper.
struct Kept {
    String id;
    float value, min, step, sent;
    float prev = NAN;   // the level sent before `sent`: a report still on its way may show it
    float usual = NAN;  // wake-up: the level before it rang (`value` is the wake level it climbs to)
};
std::vector<Kept> g_sleepLevels;
uint32_t g_sleepFadeSentAt = 0;
uint32_t g_restoreCheckAt = 0;   // when to check the levels came back; 0 = no check due
uint8_t g_restoreTries = 0;
bool g_bootRestore = false;      // levels from before a restart, put back once the zone is quiet
constexpr uint8_t RESTORE_TRIES = 3;
constexpr uint32_t RESTORE_CHECK_MS = 3000;

void saveSleepLevels() {
    String blob;
    for (const Kept &k : g_sleepLevels) blob += k.id + "\t" + String(k.value, 2) + "\n";
    settings::setSleepLevels(blob);
}

void loadSleepLevels() {
    String blob = settings::sleepLevels();
    int at = 0;
    while (at < (int)blob.length()) {
        int tab = blob.indexOf('\t', at), nl = blob.indexOf('\n', at);
        if (tab < 0 || nl < 0 || tab > nl) break;
        g_sleepLevels.push_back({blob.substring(at, tab), blob.substring(tab + 1, nl).toFloat(), 0, 0, NAN});
        at = nl + 1;
    }
    g_bootRestore = !g_sleepLevels.empty();
    if (g_bootRestore) Serial.printf("[sleep] %u volume(s) to put back from before the restart\n", (unsigned)g_sleepLevels.size());
}

void publishSleep() {
    uint32_t ends = g_sleep.endsAt;
    bool waits = g_sleep.waitingSongEnd;
    bool song = g_sleep.finishSong, pausing = g_sleep.paused;
    update([&](Snapshot &s) {
        s.sleepSet = g_sleep.active();
        s.sleepEndsAtMs = waits || pausing ? 0 : ends;
        s.sleepWaitsSong = waits;
        s.sleepPausing = pausing;
        s.sleepFinishSong = song;
        s.sleepFromMs = g_sleepFrom;
    });
}

// Sends each output its share of its kept level, on its own step; an output whose value would
// not change is left alone (a 10 min fade ticks every 2 s, most ticks move nothing).
int setLevels(std::vector<Kept> &levels, float level, bool force) {
    int sent = 0;
    for (Kept &k : levels) {
        float v = level >= 1 ? k.value : k.min + (k.value - k.min) * level;
        if (level < 1 && k.step > 0) v = k.min + roundf((v - k.min) / k.step) * k.step;
        if (!force && v == k.sent) continue;
        k.prev = k.sent;
        k.sent = v;
        Command c{};
        c.type = CmdType::VolumeSet;
        c.value = v;
        strlcpy(c.arg, k.id.c_str(), sizeof c.arg);
        source().command(c);
        sent++;
    }
    return sent;
}

void sleepSetLevels(float level, bool force = false) {
    int sent = setLevels(g_sleepLevels, level, force);
    if (sent) Serial.printf("[sleep] volume at %d %% of its level on %d output(s)\n", (int)lroundf(level * 100), sent);
}

// The levels go back, then are checked a few seconds later (and sent again if one did not take).
void sleepRestore(uint32_t now) {
    sleepSetLevels(1, true);
    g_restoreTries = 1;
    g_restoreCheckAt = now + RESTORE_CHECK_MS;
    if (!g_restoreCheckAt) g_restoreCheckAt = 1;
}

void checkRestore(uint32_t now, const std::vector<OutputInfo> &outputs, bool playing) {
    if (g_bootRestore && !g_sleep.active() && !playing && !outputs.empty()) {
        for (const Kept &k : g_sleepLevels)
            for (const OutputInfo &o : outputs)
                if (o.id == k.id) {
                    g_bootRestore = false;
                    Serial.println("[sleep] putting back the volumes from before the restart");
                    sleepRestore(now);
                    return;
                }
    }
    if (!g_restoreCheckAt || (int32_t)(now - g_restoreCheckAt) < 0) return;
    std::vector<Kept> wrong;
    for (const Kept &k : g_sleepLevels)
        for (const OutputInfo &o : outputs)
            if (o.id == k.id && fabsf(o.value - k.value) > (o.step > 0 ? o.step : 1) / 2 + 0.01f) wrong.push_back(k);
    if (wrong.empty()) {
        Serial.println("[sleep] volumes checked: back where they were");
    } else if (g_restoreTries < RESTORE_TRIES) {
        g_restoreTries++;
        Serial.printf("[sleep] %u volume(s) not back yet: sending again (%u/%u)\n", (unsigned)wrong.size(),
                      (unsigned)g_restoreTries, (unsigned)RESTORE_TRIES);
        std::vector<Kept> all = g_sleepLevels;
        g_sleepLevels = wrong;
        sleepSetLevels(1, true);
        g_sleepLevels = all;
        g_restoreCheckAt = now + RESTORE_CHECK_MS;
        return;
    } else {
        String msg = tr(Str::SleepNotRestored);
        Serial.printf("[sleep] %s on %u output(s)\n", msg.c_str(), (unsigned)wrong.size());
        update([&](Snapshot &s) {
            s.commandError = msg;
            s.commandErrorAt = millis();
        });
    }
    g_restoreCheckAt = 0;
    if (!g_sleep.active() || !g_sleep.fading) g_sleepLevels.clear();
    settings::setSleepLevels("");
}

// ---- Wake-up (net task only) ----

wake::Alarm g_alarm;
std::vector<Kept> g_wakeLevels;   // the wake levels the rise climbs to, and the usual ones before it
uint32_t g_wakeAt = 0, g_wakeSentAt = 0;   // the rise: when it began, the last step sent
uint32_t g_wakeRisenAt = 0;       // the rise reached the wake level: a hand still sets it for a while
uint32_t g_wakeHandAt = 0;        // a volume command from the screen or the console while it rang
String g_wakeHandId;              // ... for that output ("" = every output)
uint32_t g_wakeAskedAt = 0;       // waiting for the wake-up's zone to be the followed one
uint32_t g_wakeStopAt = 0;        // "Stop" paused it: the levels go back a moment later
String g_wakeTarget, g_wakePrevPin;
bool g_wakeRestorePin = false;    // the wake-up moved the pin: it goes back when it ends
bool g_wakeHifiChecked = false;   // the zone's hi-fi was looked at (and switched on if it was off)
uint32_t g_wakeHifiReadyAt = 0;   // switched on: the music waits until then (millis())
bool g_wakeHeard = false;         // the zone was seen playing since the play went out
bool g_wakeOnRadio = false;       // this wake-up tried the radio already: no second backup

// The player that switches the followed zone's system (src/net/hifi.h), empty if none.
String hifiFor(const std::vector<OutputInfo> &outputs) {
    std::vector<String> ids;
    for (const OutputInfo &o : outputs) ids.push_back(o.id);
    xSemaphoreTake(g_lock, portMAX_DELAY);
    String zoneName = g_snap.zoneName;
    std::vector<HifiDevice> players = g_snap.hifi;
    xSemaphoreGive(g_lock);
    return hifi::deviceForZone(hifi::parseLinks(settings::hifiLinks()), ids, zoneName, players);
}

// The player of a zone known only by its name (the music server down: no outputs to look at):
// a link saved for an output of that name, else the player named like it.
String hifiForName(const String &zoneName) {
    for (const hifi::Link &l : hifi::parseLinks(settings::hifiLinks()))
        if (hifi::sameName(l.outputName, zoneName)) return l.device == hifi::NO_DEVICE ? String() : l.device;
    xSemaphoreTake(g_lock, portMAX_DELAY);
    std::vector<HifiDevice> players = g_snap.hifi;
    xSemaphoreGive(g_lock);
    return hifi::guess(zoneName, players);
}

void publishWake(bool ringing) {
    update([&](Snapshot &s) { s.wakeRinging = ringing; });
}

// wake::failureText(), on the screen.
const char *failureLabel(wake::Failure f) {
    switch (f) {
        case wake::Failure::ZoneNotFound: return tr(Str::WakeFailZone);
        case wake::Failure::NoZone: return tr(Str::WakeNoZonePlay);
        case wake::Failure::NoAnswer: return tr(Str::WakeFailNoAnswer);
        case wake::Failure::NeverPlayed: return tr(Str::WakeFailSilent);
        default: return tr(Str::WakeFailStopped);
    }
}

void wakeFailed(const String &why) {
    Serial.printf("[wake] %s\n", why.c_str());
    update([&](Snapshot &s) {
        s.commandError = i18n::fmt(Str::WakeFailed, why.c_str());
        s.commandErrorAt = millis();
    });
}

void endWake(const char *why) {
    Serial.printf("[wake] %s\n", why);
    g_wakeAt = g_wakeAskedAt = g_wakeStopAt = g_wakeRisenAt = g_wakeHandAt = 0;
    g_wakeHifiChecked = false;
    g_wakeHifiReadyAt = 0;
    g_wakeHeard = g_wakeOnRadio = false;
    g_wakeLevels.clear();
    if (g_sleepLevels.empty()) settings::setSleepLevels("");
    if (g_wakeRestorePin) {   // the panel follows what it followed before
        g_wakeRestorePin = false;
        settings::setZone(g_wakePrevPin);
        source().zoneSelectionChanged();
    }
    publishWake(false);
}

void wakeRestoreUsual();

// The wake-up made no sound: the radio on the zone's HEOS player instead, once (wake::backupDue).
// The player is the zone's hi-fi (linked on the page or by `hifi link`, or named like the zone).
// `auto` only: the panel follows the player to run the rise there. false = no backup.
bool wakeBackup(uint32_t now, wake::Failure f, const std::vector<OutputInfo> *outputs) {
#if defined(SOURCE_HEOS)
    if (!wake::backupDue(f, settings::wakeRadio().length() > 0, g_wakeOnRadio)) return false;
    String zoneName = settings::wakeZoneName();
    if (!zoneName.length()) {   // the wake-up rings the followed zone
        xSemaphoreTake(g_lock, portMAX_DELAY);
        zoneName = g_snap.zoneName;
        xSemaphoreGive(g_lock);
    }
    if (settings::source() != settings::SourceKind::Auto) {
        Serial.println("[wake] no backup radio: it needs Music from set to Automatic");
        return false;
    }
    String dev = outputs && !outputs->empty() ? hifiFor(*outputs) : hifiForName(zoneName);
    String zone = dev.length() ? heosZoneNamed(dev) : String();
    if (!zone.length()) {
        Serial.printf("[wake] no backup radio: no HEOS player known for \"%s\" (`hifi link`)\n", zoneName.c_str());
        return false;
    }
    wakeFailed(i18n::fmt(Str::WakeRadioInstead, failureLabel(f), dev.c_str()));
    if (!g_wakeLevels.empty()) wakeRestoreUsual();   // the server's outputs as they were
    g_wakeLevels.clear();
    g_wakeAt = g_wakeStopAt = g_wakeRisenAt = g_wakeHandAt = 0;
    g_wakeHifiChecked = false;
    g_wakeHifiReadyAt = 0;
    g_wakeHeard = false;
    g_wakeOnRadio = true;
    followPlayer(zone);
    g_wakeTarget = zone;
    g_wakeAskedAt = now ? now : 1;
    publishWake(true);
    return true;
#else
    (void)now, (void)f, (void)outputs;
    return false;
#endif
}

// Time to wake up: make the wake-up's zone the followed one (its outputs and state are what the
// panel reads), then begin once it answers. In `auto` the zone may be on the other side of the
// zone list (a HEOS player while the music server is followed, or the reverse): the panel moves.
void ringWake(uint32_t now) {
    if (g_wakeAt || g_wakeAskedAt) return;
    xSemaphoreTake(g_lock, portMAX_DELAY);
    auto zones = g_snap.zones;
    auto others = g_snap.otherZones;
    String followed = g_snap.zoneId;
    xSemaphoreGive(g_lock);
    String id = settings::wakeZoneId(), name = settings::wakeZoneName(), target = followed;
    bool otherSide = false;
    if (id.length()) {
        int i = zones ? wake::findZone(*zones, id, name) : -1;
        const ZoneInfo *z = i >= 0 ? &(*zones)[i] : nullptr;
        if (!z && others) {
            int j = wake::findZone(*others, id, name);
            if (j >= 0) {
                z = &(*others)[j];
                otherSide = true;
            }
        }
        if (!z) {
            if (!wakeBackup(now, wake::Failure::ZoneNotFound, nullptr)) wakeFailed(i18n::fmt(Str::WakeZoneNotFound, name.c_str()));
            return;
        }
        if (z->id != id) settings::setWakeZone(z->id, z->name);   // renamed by a group change: follow it
        target = z->id;
    }
    if (!target.length()) {
        if (!wakeBackup(now, wake::Failure::NoZone, nullptr)) wakeFailed(tr(Str::WakeNoZonePlay));
        return;
    }
#if defined(SOURCE_HEOS)
    if (otherSide && !onHeos()) {          // a player: followed without touching the server's pin
        followPlayer(target);
        Serial.printf("[wake] following the player \"%s\" to wake up there\n", name.c_str());
    } else if (otherSide) {                // a server zone: pinned, and the pin goes back after
        g_wakePrevPin = settings::get().zoneId;
        g_wakeRestorePin = true;
        pickOtherZone(target);
        Serial.printf("[wake] following \"%s\" to wake up there\n", name.c_str());
    } else if (target != followed && hifiFollowedByAuto()) {
        followPlayer(target);
        Serial.printf("[wake] following the player \"%s\" to wake up there\n", name.c_str());
    } else
#endif
    if (target != followed) {
        g_wakePrevPin = settings::get().zoneId;
        g_wakeRestorePin = true;
        settings::setZone(target);
        source().zoneSelectionChanged();
        Serial.printf("[wake] following \"%s\" to wake up there\n", name.c_str());
    }
    (void)otherSide;
    g_wakeTarget = target;
    g_wakeAskedAt = now ? now : 1;
    publishWake(true);
}

// The levels from before the wake-up, back for the next play (Stop, or a pause during the rise).
void wakeRestoreUsual() {
    for (Kept &k : g_wakeLevels) k.value = k.usual;
    setLevels(g_wakeLevels, 1, true);
}

// The zone plays, from silence: each output with an absolute volume is set to its floor, then the
// play goes out and the rise climbs to its wake level (remembered; the first time, the volume it
// had). A zone already playing is left alone.
void beginWake(uint32_t now, bool playing, const std::vector<OutputInfo> &outputs) {
    if (playing) {
        endWake("time to wake up: the zone already plays, left as it is");
        return;
    }
    g_wakeLevels.clear();
    String savedBlob = settings::wakeLevels(), blob = savedBlob;
    std::vector<wake::Level> saved = wake::parseLevels(savedBlob);
    for (const OutputInfo &o : outputs) {
        if (o.volumeType != "number" && o.volumeType != "db") continue;
        float usual = o.value;
        for (const Kept &k : g_sleepLevels)   // a sleep timer's levels not yet back are the usual ones
            if (k.id == o.id) usual = k.value;
        float target = wake::targetLevel(saved, o.id, usual);
        if (o.max > o.min) target = fminf(fmaxf(target, o.min), o.max);   // a level saved on another scale
        Kept k{o.id, target, o.min, o.step > 0 ? o.step : 1, o.value};
        k.usual = usual;
        g_wakeLevels.push_back(k);
        Serial.printf("[wake] \"%s\": %.1f to %.1f (usual %.1f)\n", o.name.c_str(), o.min, target, usual);
        blob = wake::withLevel(blob, o.id, target);   // the first wake-up of an output sets its level
    }
    if (blob != savedBlob) settings::setWakeLevels(blob);
    if (g_sleepLevels.empty()) {   // a restart mid-rise must not leave the next play at a whisper
        String usualBlob;
        for (const Kept &k : g_wakeLevels) usualBlob += k.id + "\t" + String(k.usual, 2) + "\n";
        settings::setSleepLevels(usualBlob);
    }
    setLevels(g_wakeLevels, wake::START_LEVEL, true);
    // On a HEOS player, the radio saved for it; on the music server, the music chosen for it,
    // found by name in the library. Else what the zone had.
    String music = settings::wakeMusic();
    bool played = false, player = false;
#if defined(SOURCE_HEOS)
    player = onHeos();
    String radio = settings::wakeRadio();
    if (player && radio.length()) {
        g_wakeOnRadio = true;   // tried: a silent radio is not tried again as a backup
        played = heosPlayUrl(g_wakeTarget, radio);
        if (!played) wakeFailed(tr(Str::WakeRadioNoStart));
    }
#endif
    if (!played && !player && music.length() && board::HAS_LIBRARY) {
        played = lib::playByName(music);
        if (!played) wakeFailed(i18n::fmt(Str::WakeMusicNotFound, music.c_str()));
    }
    if (!played) {
        Command c{};
        c.type = CmdType::Control;
        strlcpy(c.arg, "play", sizeof c.arg);
        source().command(c);
    }
    now = millis();   // the search took a moment
    g_wakeAt = now ? now : 1;
    g_wakeSentAt = now;
    Serial.printf("[wake] time to wake up: playing, the volume rising to the wake level over %u s on %u output(s)\n",
                  (unsigned)(wake::RAMP_MS / 1000), (unsigned)g_wakeLevels.size());
}

// "Stop" on the screen (or `wake stop`): pause, and the usual levels back once the pause took.
void stopWake(uint32_t now) {
    if (g_wakeAskedAt && !g_wakeAt) {
        endWake("stopped before it played");
        return;
    }
    if (!g_wakeAt || g_wakeStopAt) return;
    Command c{};
    c.type = CmdType::Control;
    strlcpy(c.arg, "pause", sizeof c.arg);
    source().command(c);
    g_wakeStopAt = now ? now : 1;
    Serial.println("[wake] stopped: pausing");
}

void tickWake(uint32_t now) {
    static uint32_t lastCheck = 0;
    if (now - lastCheck >= 1000) {
        lastCheck = now;
        time_t t = time(nullptr);
        struct tm lt;
        localtime_r(&t, &lt);
        if (g_alarm.due(lt, settings::wakeOn(), settings::wakeMinute(), settings::wakeDays())) {
            if (settings::wakeSkip()) {   // skipped this once: the next one rings as usual
                settings::setWakeSkip(false);
                Serial.println("[wake] time to wake up: skipped this once");
            } else {
                ringWake(now);
            }
            if (settings::wakeDays() & wake::ONCE) {   // once: done, it turns itself off
                settings::setWake(false, settings::wakeMinute(), settings::wakeDays());
                Serial.println("[wake] once: now off");
            }
        }
    }
    if (!g_wakeAt && !g_wakeAskedAt) return;
    xSemaphoreTake(g_lock, portMAX_DELAY);
    bool playing = g_snap.playing();
    String followed = g_snap.zoneId;
    std::vector<OutputInfo> outputs = g_snap.outputs;
    xSemaphoreGive(g_lock);
    if (!g_wakeAt) {   // waiting for the zone
        if (followed == g_wakeTarget && !outputs.empty()) {
            // A hi-fi linked to the zone and in standby: on first, the music once the amplifier is up.
            if (!g_wakeHifiChecked) {
                g_wakeHifiChecked = true;
                String dev = playing ? String() : hifiFor(outputs);
                if (dev.length() && hifi::powerState(dev) == 0 && hifi::switchOn(dev)) {
                    g_wakeHifiReadyAt = millis() + hifi::SETTLE_MS;
                    Serial.printf("[wake] %s switched on: the music in %u s\n", dev.c_str(),
                                  (unsigned)(hifi::SETTLE_MS / 1000));
                }
            }
            if (g_wakeHifiReadyAt && (int32_t)(now - g_wakeHifiReadyAt) < 0) return;
            g_wakeAskedAt = 0;
            beginWake(now, playing, outputs);
        } else if (now - g_wakeAskedAt > 20000) {
            g_wakeAskedAt = 0;
            if (!wakeBackup(now, wake::Failure::NoAnswer, nullptr)) {
                wakeFailed(tr(Str::WakeFailNoAnswer));
                endWake("gave up");
            }
        }
        return;
    }
    if (g_wakeStopAt) {
        if (now - g_wakeStopAt >= sleeptimer::RESTORE_AFTER_MS) {
            wakeRestoreUsual();
            endWake("the volume back to its usual level for the next play");
        }
        return;
    }
    uint32_t elapsed = now - g_wakeAt;
    if (playing) g_wakeHeard = true;
    if (!playing && elapsed > 10000) {   // paused by someone, or it never started
        if (!g_wakeHeard && !g_wakeRisenAt && wakeBackup(now, wake::Failure::NeverPlayed, &outputs)) return;
        if (g_wakeRisenAt) {   // after the rise: the volume is where the morning left it
            endWake("the zone stopped");
            return;
        }
        wakeRestoreUsual();
        endWake("the zone stopped: the volume back to its usual level");
        return;
    }
    // A hand on the volume during the rise or just after it: that level wins, the rise stops there,
    // and it is the wake level of the mornings to come. The panel's own volume buttons and console
    // are known for sure (the rise stops at once, the level is read once the server reported it);
    // another remote shows as a value outside the last two levels sent (inside, it is a report
    // still catching up). A report with no volume in it (a track loading) is no hand.
    if (g_wakeHandAt && now - g_wakeHandAt < 2000) return;
    if (now - g_wakeSentAt < 2000 && !g_wakeHandAt) return;
    bool hand = false;
    String blob = settings::wakeLevels();
    for (const Kept &k : g_wakeLevels)
        for (const OutputInfo &o : outputs) {
            if (o.id != k.id || isnan(k.sent)) continue;
            if (o.volumeType != "number" && o.volumeType != "db") continue;
            float lo = isnan(k.prev) ? k.sent : fminf(k.prev, k.sent), hi = isnan(k.prev) ? k.sent : fmaxf(k.prev, k.sent);
            float tol = k.step * 1.5f + 0.01f;
            bool ours = g_wakeHandAt && (!g_wakeHandId.length() || g_wakeHandId == o.id);
            if (ours || o.value < lo - tol || o.value > hi + tol) {
                hand = true;
                blob = wake::withLevel(blob, o.id, o.value);
                Serial.printf("[wake] \"%s\" wake level now %.1f\n", o.name.c_str(), o.value);
            }
        }
    if (g_wakeHandAt && !hand) {   // the server never reported a level: nothing to keep
        endWake("the volume was changed by hand: the rise stops there");
        return;
    }
    if (hand) {
        settings::setWakeLevels(blob);
        endWake(g_wakeRisenAt ? "the volume was changed by hand: kept for the next wake-ups"
                              : "the volume was changed by hand: the rise stops there, kept for the next wake-ups");
        return;
    }
    g_wakeSentAt = now;
    if (g_wakeRisenAt) {   // risen: only watching for a hand a little longer
        if (now - g_wakeRisenAt >= wake::WATCH_MS) endWake("the volume is at its wake level");
        return;
    }
    float level = wake::rampLevel(elapsed);
    setLevels(g_wakeLevels, level, false);
    if (level >= 1) {
        g_wakeRisenAt = now ? now : 1;
        Serial.println("[wake] at the wake level: a hand on the volume in the next 2 min sets it for the next wake-ups");
    }
}

// CmdType::SleepTimer: value = minutes (0 = cancel), direction = finish the song first;
// arg "extend" = add `value` minutes to the running timer.
void runSleepTimer(const Command &c, uint32_t now) {
    uint32_t minutes = (uint32_t)c.value;
    if (!strcmp(c.arg, "wake-now")) {   // the console's `wake now`: ring the wake-up at once
        ringWake(now);
    } else if (!strcmp(c.arg, "wake-stop")) {   // "Stop" on the screen, `wake stop`
        stopWake(now);
    } else if (!strcmp(c.arg, "song")) {   // the page's switch: this timer lets the song finish, or not
        if (g_sleep.active() && !g_sleep.paused && !g_sleep.waitingSongEnd) g_sleep.finishSong = c.direction != 0;
    } else if (!strcmp(c.arg, "extend")) {
        if (!g_sleep.active() || g_sleep.paused) {
            Serial.println("[sleep] nothing to extend");
            return;
        }
        if (!g_sleep.remainingMs(now)) g_sleepFrom = now;   // counted from now: a new span
        if (g_sleep.extend(now, minutes).action == sleeptimer::Action::Restore) sleepRestore(now);
        Serial.printf("[sleep] %u min more: pause in %u min\n", (unsigned)minutes,
                      (unsigned)((g_sleep.remainingMs(now) + 59999) / 60000));
    } else if (minutes) {
        if (g_sleep.fading) sleepRestore(now);
        g_sleep.start(now, minutes, c.direction != 0);
        g_sleepFrom = now;
        Serial.printf("[sleep] pause in %u min%s\n", (unsigned)minutes, c.direction ? ", after the song playing then" : "");
    } else {
        if (g_sleep.cancel().action == sleeptimer::Action::Restore) sleepRestore(now);
        Serial.println("[sleep] timer off");
    }
    publishSleep();
}

// The sleep timer is over and asked for the hi-fi off: the player linked to the followed zone and
// its amplifier go off at `at`, unless the zone plays again by then.
void sleepHifiOff(uint32_t at) {
    if (!settings::timerHifiOff()) return;
    xSemaphoreTake(g_lock, portMAX_DELAY);
    std::vector<OutputInfo> outputs = g_snap.outputs;
    String zone = g_snap.zoneId;
    xSemaphoreGive(g_lock);
    String dev = hifiFor(outputs);
    if (!dev.length()) {
        Serial.println("[sleep] no hi-fi linked to this zone: nothing to switch off");
        return;
    }
    Serial.printf("[sleep] %s and its amplifier go off in %u s\n", dev.c_str(), (unsigned)((at - millis()) / 1000));
    hifi::switchOffAt(dev, at, zone);
}

void tickSleep(uint32_t now) {
    if (!g_sleep.active() && !g_restoreCheckAt && !g_bootRestore) return;
    xSemaphoreTake(g_lock, portMAX_DELAY);
    bool playing = g_snap.playing();
    int32_t pos = g_snap.positionAt(now);
    uint32_t dur = g_snap.durationMs;
    std::vector<OutputInfo> outputs = g_snap.outputs;
    xSemaphoreGive(g_lock);
    checkRestore(now, outputs, playing);
    if (!g_sleep.active()) return;
    bool wasWaiting = g_sleep.waitingSongEnd, wasPaused = g_sleep.paused;
    sleeptimer::Step st = g_sleep.tick(now, playing, g_trackKey, pos, dur);
    switch (st.action) {
        case sleeptimer::Action::Fade:
            if (g_sleepLevels.empty()) {   // the first step: remember where every output stood
                for (const OutputInfo &o : outputs)
                    if (o.volumeType == "number" || o.volumeType == "db")
                        g_sleepLevels.push_back({o.id, o.value, o.min, o.step, o.value});
                saveSleepLevels();
            } else {
                for (Kept &k : g_sleepLevels)   // levels from before a restart: learn each range
                    for (const OutputInfo &o : outputs)
                        if (o.id == k.id && k.step == 0) {
                            k.min = o.min;
                            k.step = o.step > 0 ? o.step : 1;
                        }
                g_bootRestore = false;   // this fade's restore puts them back
            }
            if (now - g_sleepFadeSentAt >= 2000) {
                g_sleepFadeSentAt = now;
                sleepSetLevels(st.level);
            }
            break;
        case sleeptimer::Action::Pause: {
            Serial.println("[sleep] time is up: pausing");
            publishSleep();   // the count-down is over: the screen says "pausing"
            Command c{};
            c.type = CmdType::Control;
            strlcpy(c.arg, "pause", sizeof c.arg);
            source().command(c);
            // Once the pause took and the usual levels are back, so the next play is not a whisper.
            sleepHifiOff(now + sleeptimer::RESTORE_AFTER_MS + 5000);
            break;
        }
        case sleeptimer::Action::Restore:
            Serial.println("[sleep] volume put back, timer over");
            sleepRestore(now);
            break;
        case sleeptimer::Action::None:
            if (!g_sleep.active()) {
                Serial.println(wasPaused ? "[sleep] timer over" : "[sleep] time is up, nothing playing: timer over");
                if (!wasPaused) sleepHifiOff(now + 1000);   // the music was already stopped: the hi-fi still goes off
            }
            break;
    }
    if (g_sleep.waitingSongEnd && !wasWaiting) Serial.println("[sleep] time is up: pausing after this song");
    if (!g_sleep.active() || wasWaiting != g_sleep.waitingSongEnd) publishSleep();
}

// A queued user action: the library, the queue and the zone choice are the panel's own business,
// everything else is the source's.
void handleCommand(const Command &c) {
    if (c.type == CmdType::Library) {   // its own module: browse session, levels, thumbnails
        if (board::HAS_LIBRARY) lib::run((LibOp)c.direction, (int)c.value, String(c.arg));
        return;
    }
    if (c.type == CmdType::Queue) {
        if (board::HAS_QUEUE) q::run((QueueOp)c.direction, (uint32_t)strtoul(c.arg, nullptr, 10));
        return;
    }
#if BOARD_HAS_GROUPING
    if (c.type == CmdType::Group) {
        runGroup(String(c.arg), c.direction > 0);
        return;
    }
    if (c.type == CmdType::Transfer) {
        runTransfer(String(c.arg));
        return;
    }
#endif
    if (c.type == CmdType::SleepTimer) {
        runSleepTimer(c, millis());
        return;
    }
    if ((c.type == CmdType::Volume || c.type == CmdType::VolumeSet) && g_wakeAt && !g_wakeStopAt && !g_wakeHandAt) {
        g_wakeHandAt = millis();   // a hand on the volume while it rings (tickWake reads the level)
        if (!g_wakeHandAt) g_wakeHandAt = 1;
        g_wakeHandId = c.arg;
    }
    if (c.type == CmdType::Zone && c.direction == 1) {
        pickOtherZone(String(c.arg));
        return;
    }
    if (c.type == CmdType::Zone && hifiFollowedByAuto()) {
        g_wantedZone = c.arg;   // a player, or "" for whichever plays: the server's pin stays
        Serial.printf("[net] hi-fi player %s\n", c.arg[0] ? c.arg : "auto (follow the playing one)");
        source().zoneSelectionChanged();
        return;
    }
    if (c.type == CmdType::Zone) {
        settings::setZone(String(c.arg));
        Serial.printf("[net] zone %s\n", c.arg[0] ? c.arg : "auto (follow the playing zone)");
#if defined(SOURCE_HEOS)
        if (followBoxInstead(String(c.arg))) return;
#endif
        source().zoneSelectionChanged();   // re-pick at once
        return;
    }
    if (c.type == CmdType::Seek) {
        // The position is ours to move before the server confirms: its next report would be read
        // as a seek (empty window) anyway, but a screen waiting for it shows the old second.
        g_clock.reset();
        update([&](Snapshot &s) {
            s.positionMs = (int32_t)c.value / 1000 * 1000;   // the server seeks in whole seconds
            s.positionAtMs = millis();
            s.positionUncertaintyMs = -1;
        });
    }
    source().command(c);
}

// ---- Task ----

void resetSession() {
    source().reset();
    g_trackKey = "";
    update([](Snapshot &s) {
        s.companion = "";
        s.zoneId = s.zoneName = "";
    });
    clearTrack();
}

// Wi-Fi scan, asynchronous: on request (on-screen setup), when the portal opens, and every 30 s
// while the portal runs with no phone on it (a scan moves the radio off the AP's channel).
void tickScan() {
    int n = WiFi.scanComplete();
    if (n >= 0) {
        auto nets = std::make_shared<std::vector<WifiNet>>();
        for (int i = 0; i < n; i++) {
            String ssid = WiFi.SSID(i);
            if (!ssid.length()) continue;   // hidden networks
            int8_t rssi = (int8_t)WiFi.RSSI(i);
            bool open = WiFi.encryptionType(i) == WIFI_AUTH_OPEN;
            auto same = std::find_if(nets->begin(), nets->end(), [&](const WifiNet &w) { return w.ssid == ssid; });
            if (same == nets->end()) nets->push_back({ssid, rssi, open});
            else if (rssi > same->rssi) same->rssi = rssi;
        }
        WiFi.scanDelete();
        String saved = settings::get().wifiSsid;
        g_savedHeard = saved.length() && std::any_of(nets->begin(), nets->end(), [&](const WifiNet &w) { return w.ssid == saved; });
        std::sort(nets->begin(), nets->end(), [](const WifiNet &a, const WifiNet &b) { return a.rssi > b.rssi; });
        Serial.printf("[net] Wi-Fi scan: %u networks\n", (unsigned)nets->size());
        update([&](Snapshot &s) {
            s.networks = nets;
            s.networksSerial++;
            s.scanning = false;
        });
        return;
    }
    if (n == WIFI_SCAN_RUNNING) return;
    uint32_t now = millis();
    bool periodic = portal::active() && now - g_lastScanAt > 30000 && WiFi.softAPgetStationNum() == 0;
    if (!g_scanRequested && !periodic) return;
    g_scanRequested = false;
    g_lastScanAt = now;
    if (WiFi.scanNetworks(true) == WIFI_SCAN_FAILED) {
        Serial.println("[net] Wi-Fi scan could not start");
        update([](Snapshot &s) { s.scanning = false; });
        return;
    }
    update([](Snapshot &s) { s.scanning = true; });
}

bool chooseSource(uint32_t now);   // below, next to the sources

void task(void *) {
    bool wifiStarted = false;

    WiFi.persistent(false);   // credentials live in our NVS namespace, not the driver's
    if (coprocessor::updateIfNeeded([](const String &msg) { setPhase(Phase::WifiConnecting, msg); })) {
        delay(1500);
        board::restart();
    }
    WiFi.setAutoReconnect(true);
    loadSleepLevels();
    WiFi.onEvent([](arduino_event_id_t, arduino_event_info_t info) {
        g_lastDisconnectReason = info.wifi_sta_disconnected.reason;
    }, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);

    for (;;) {
        if (g_paused) {
            delay(50);
            continue;
        }
        portal::loop();
        tickScan();
        if (portal::savedAndRestartPending()) {
            delay(1500);   // let the confirmation page reach the phone
            board::restart();
        }
        if (g_portalRequested) {
            g_portalRequested = false;
            openPortalNow();
        }
        if (g_reconnectRequested) {
            g_reconnectRequested = false;
            WiFi.disconnect();
            WiFi.setAutoReconnect(true);
            g_staHeld = false;
            wifiStarted = false;
            resetSession();
        }

        settings::Settings st = settings::get();
        if (!st.wifiSsid.length()) {
            openPortalNow();
            setPhase(Phase::Setup, tr(Str::WifiNotSetUp));
            delay(10);
            continue;
        }

        if (WiFi.status() != WL_CONNECTED) {
            uint32_t now = millis();
            if (!g_wifiDownSince) g_wifiDownSince = now;
            if (portal::active() && wifiStarted) {
                if (!g_staHeld && now - g_wifiAttemptAt >= WIFI_TIMEOUT_MS) {
                    WiFi.setAutoReconnect(false);
                    WiFi.disconnect();
                    g_staHeld = true;
                    g_savedHeard = false;
                    g_scanRequested = true;   // the page's list, now that the driver can scan
                    Serial.printf("[net] setup portal open: not trying \"%s\" until a scan hears it\n",
                                  st.wifiSsid.c_str());
                } else if (g_staHeld && g_savedHeard) {
                    g_savedHeard = false;
                    g_staHeld = false;
                    Serial.printf("[net] \"%s\" heard again, joining\n", st.wifiSsid.c_str());
                    WiFi.setAutoReconnect(true);
                    WiFi.begin(st.wifiSsid.c_str(), st.wifiPass.c_str());
                    g_wifiAttemptAt = now;
                }
            } else if (!wifiStarted || now - g_wifiAttemptAt > WIFI_TIMEOUT_MS) {
                if (wifiStarted) {
                    setPhase(Phase::WifiFailed, i18n::fmt(Str::WifiCannotJoin, st.wifiSsid.c_str(),
                                                          disconnectReasonText(g_lastDisconnectReason)));
                } else {
                    setPhase(Phase::WifiConnecting, i18n::fmt(Str::WifiJoining, st.wifiSsid.c_str()));
                }
                if (!portal::active()) WiFi.mode(WIFI_STA);
                WiFi.begin(st.wifiSsid.c_str(), st.wifiPass.c_str());
                wifiStarted = true;
                g_wifiAttemptAt = now;
            }
            if (now - g_wifiDownSince > WIFI_PORTAL_AFTER_MS && !portal::active()) {
                openPortalNow();
                g_wifiAttemptAt = now - WIFI_TIMEOUT_MS;   // hold the station now, not after this try
            }
            ota::tick(false);   // tells the rollback window the link is down, nothing else
            delay(20);
            continue;
        }

        if (g_wifiDownSince) {
            g_wifiDownSince = 0;
            if (g_staHeld) WiFi.setAutoReconnect(true);
            g_staHeld = false;
            String ip = WiFi.localIP().toString();
            Serial.printf("[net] Wi-Fi up, ip %s, rssi %d dBm\n", ip.c_str(), WiFi.RSSI());
            update([&](Snapshot &s) { s.staIp = ip; });
            closePortal();
            startMdns();
            if (!esp_sntp_enabled()) {   // wall clock for the idle screen; TZ is set by the UI
                esp_sntp_setoperatingmode(ESP_SNTP_OPMODE_POLL);
                esp_sntp_setservername(0, "pool.ntp.org");
                esp_sntp_init();
            }
        }

        uint32_t now = millis();
        static uint32_t lastHeapWarn = 0;
        size_t freeInternal = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
        if (freeInternal < 20 * 1024 && now - lastHeapWarn > 30000) {
            lastHeapWarn = now;
            Serial.printf("[net] WARNING: internal RAM low: %u KB free (min %u KB)\n", (unsigned)(freeInternal / 1024),
                          (unsigned)(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL) / 1024));
        }
        ota::tick(true);   // update check (boot + daily) and a confirmed install; no server needed
        weather::tick(now);   // for the idle clock; it has its own schedule and needs no source
        news::tick(now);
        lyricsdevice::tick(now);   // only after the owner opted in (lyrics_device_rules.h)
        hifi::tick(now);   // players on the network, their power, a switch-off waiting its time
        if (!chooseSource(now)) {
            delay(20);
            continue;
        }
        if (!source().ready() && !source().connect(now)) {
            delay(20);
            continue;
        }

        Command cmd;
        while (xQueueReceive(g_commands, &cmd, 0) == pdTRUE) handleCommand(cmd);
        source().pump();   // a source that is pushed to reads its socket; a polled one does nothing
        tickSleep(millis());
        tickWake(millis());

        now = millis();
        if (source().zonesDue(now)) {
            if (!source().refreshZones()) {
                delay(200);
                continue;
            }
            internal::markHealthy();   // Wi-Fi + server answered: a freshly installed image is good
        }
        if (source().nowPlayingDue(now)) source().pollNowPlaying();
        if (board::HAS_LIBRARY) lib::tick();   // next thumbnail while the library is open
        if (board::HAS_QUEUE) q::tick();       // refresh and thumbnails while the queue is open
        delay(10);
    }
}

}  // namespace

int32_t Snapshot::positionAt(uint32_t now) const {
    int32_t p = positionMs;
    if (playing()) p += (int32_t)(now - positionAtMs);
    if (durationMs && p > (int32_t)durationMs) p = durationMs;
    return p < 0 ? 0 : p;
}

// The source in use, chosen once at startup from the settings: everything above is written
// against the interface only. Switching sources means re-reading the settings, which is a
// restart (settings::setSource then board::restart), because a source owns its connection.
namespace {
CompanionSource g_companion;
#if defined(SOURCE_ROON)
DirectSource g_direct;
#endif
#if defined(SOURCE_HEOS)
HeosSource g_heos;
#endif
Source *g_source = &g_companion;
}  // namespace

Source &source() { return *g_source; }

namespace {
sourcechoice::Chooser g_chooser(settings::SourceKind::Companion, false);
String g_sourceLine;
// While the server plays, the companion is not polled, so its stored address says nothing about
// whether it still answers. Once the server stops, it is asked for its zones every few seconds.
constexpr uint32_t COMPANION_CHECK_MS = 5000;
uint32_t g_companionCheckedAt = 0;
bool g_companionAnswers = false;

template <class F>
void quietly(F &&fn) {
    g_quiet = true;
    fn();
    g_quiet = false;
}

// Auto: asks every source whether it answers, lets the chooser pick (source_choice.h) and hands
// the snapshot to the one it picked. The ones not in use are asked quietly, so the server's
// pairing goes on behind the companion's music, and the hi-fi's state is known while the server
// plays. false while nothing plays yet.
#if defined(SOURCE_HEOS)
// Behind another source, the players are asked for their state on their own schedule; the
// socket needs no more than its events read. A player is taken from the hi-fi power scan
// (hifi_power.cpp), which already knows who is on the network: no mDNS query here, whose 3 s
// would stall the net task every few seconds on a network with no HEOS player at all.
void tendHeosQuietly(uint32_t now) {
    quietly([&] {
        if (!g_heos.ready()) {
            String name, ip;
            if (hifi::knownPlayer(name, ip)) g_heos.connectTo(ip, name, now);
            if (!g_heos.ready() && g_heos.zonesDue(now)) g_heos.refreshZones();   // connected, players not listed yet
            return;
        }
        g_heos.pump();
        if (g_heos.zonesDue(now)) g_heos.refreshZones();
    });
}

bool onHeos() { return g_source == &g_heos; }

bool heosPlayUrl(const String &zoneId, const String &url) {
    return g_heos.ready() && g_heos.playUrl(heos::pidFrom(zoneId), url);
}

String heosZoneNamed(const String &device) { return g_heos.ready() ? g_heos.zoneIdNamed(device) : String(); }

// The wake-up moves to a player: on the hi-fi already, that player; else the zone list's pick.
void followPlayer(const String &zoneId) {
    if (onHeos()) {
        if (settings::source() == settings::SourceKind::Auto) g_wantedZone = zoneId;
        else settings::setZone(zoneId);
        source().zoneSelectionChanged();
    } else {
        pickOtherZone(zoneId);
    }
}
#endif

void switchTo(sourcechoice::Active active);

bool hifiFollowedByAuto() {
    return settings::source() == settings::SourceKind::Auto && g_chooser.active() == sourcechoice::Active::Heos;
}

// The source behind the music side of the automatic choice, nullptr while it is looking.
Source *musicSide() {
    switch (g_chooser.music()) {
#if defined(SOURCE_ROON)
        case sourcechoice::Active::Direct:
            return &g_direct;
#endif
        case sourcechoice::Active::Companion:
            return &g_companion;
        default:
            return nullptr;
    }
}

// The zones of the side not in use, for the zone list: the music server's while the hi-fi is
// followed, the hi-fi's players otherwise. Only what changed is published.
#if defined(SOURCE_HEOS)
constexpr uint32_t OTHER_SIDE_MS = 2000;
// The hi-fi side of the zone list, named by what it is to a listener: not the server (2026-12-15).
uint32_t g_otherAt = 0;
String g_otherSig;
#endif
void publishOtherSide(sourcechoice::Active active, uint32_t now) {
#if defined(SOURCE_HEOS)
    if (g_otherAt && now - g_otherAt < OTHER_SIDE_MS) return;
    g_otherAt = now ? now : 1;
    bool onHifi = active == sourcechoice::Active::Heos;
    Source *other = onHifi ? musicSide() : g_heos.ready() ? &g_heos : nullptr;
    std::shared_ptr<std::vector<ZoneInfo>> list = other ? other->zoneList() : nullptr;
    if (list && list->empty()) list = nullptr;
    String sig = onHifi ? "h" : "m";
    if (list)
        for (const ZoneInfo &z : *list)
            sig += z.id + "\x1f" + z.name + "\x1f" + z.state + "\x1f" + z.title + "\x1f" + z.via + "\x1e";
    if (sig == g_otherSig) return;
    g_otherSig = sig;
    update([&](Snapshot &s) {
        s.otherZones = list;
        const char *other = tr(Str::OtherSources), *server = tr(Str::MusicServer);
        s.zonesHeading = list ? (onHifi ? other : server) : "";
        s.otherHeading = list ? (onHifi ? server : other) : "";
    });
#else
    (void)active, (void)now;
#endif
}

#if defined(SOURCE_HEOS)
// The hi-fi player of a music server zone that is silent while that player plays something else
// (Spotify, AirPlay, an input the settings count): "" when not. Picking such a zone means that
// box, and the server has nothing to show for it (2026-12-17: the Roon line of a DNP playing
// Spotify showed Roon's last track, paused).
struct BoxPlaying {
    String pid, device;
};
BoxPlaying boxPlaying(const String &serverZoneId) {
    if (!serverZoneId.length() || !g_heos.ready()) return {};
    Source *music = musicSide();
    auto zones = music ? music->zoneList() : nullptr;
    if (!zones) return {};
    for (const ZoneInfo &z : *zones) {
        if (z.id != serverZoneId) continue;
        if (z.state == "playing") return {};
#if BOARD_HAS_GROUPING
        const std::vector<String> &ids = z.outputIds;
#else
        const std::vector<String> ids;
#endif
        xSemaphoreTake(g_lock, portMAX_DELAY);
        std::vector<HifiDevice> players = g_snap.hifi;
        xSemaphoreGive(g_lock);
        String dev = hifi::deviceForZone(hifi::parseLinks(settings::hifiLinks()), ids, z.name, players);
        String pid = dev.length() ? heosZoneNamed(dev) : String();
        if (!pid.length() || !g_heos.zonePlaying(pid)) return {};
        return {pid, dev};
    }
    return {};
}

// Auto: picking such a zone means its box.
String boxPlayingInstead(const String &serverZoneId) {
    return settings::source() == settings::SourceKind::Auto ? boxPlaying(serverZoneId).pid : String();
}

// A server zone was picked (and pinned): when its box plays another source, follow the box until
// the server plays again; the pin brings the panel back to that zone then. true = done here.
bool followBoxInstead(const String &serverZoneId) {
    String pid = boxPlayingInstead(serverZoneId);
    if (!pid.length() || !g_chooser.pick(true)) return false;
    g_wantedZone = pid;
    Serial.printf("[net] auto: zone %s is silent and its hi-fi plays: following the player %s\n",
                  serverZoneId.c_str(), pid.c_str());
    g_otherAt = 0;
    switchTo(g_chooser.active());
    source().zoneSelectionChanged();
    return true;
}
#endif

// A zone of the other side, picked in the zone list. A server zone is pinned as any pick is; a
// hi-fi player is followed without touching that pin (g_wantedZone).
void pickOtherZone(const String &zoneId) {
    bool toHifi = g_chooser.active() != sourcechoice::Active::Heos;
#if defined(SOURCE_HEOS)
    if (!toHifi && boxPlayingInstead(zoneId).length()) {
        settings::setZone(zoneId);
        if (followBoxInstead(zoneId)) return;
    }
#endif
    if (!g_chooser.pick(toHifi)) {
        Serial.printf("[net] zone %s: nothing to switch to\n", zoneId.c_str());
        return;
    }
    if (toHifi) {
        g_wantedZone = zoneId;
    } else {
        g_wantedZone = "";
        settings::setZone(zoneId);
    }
    Serial.printf("[net] auto: %s picked by hand\n", toHifi ? "a hi-fi player" : "a music server zone");
#if defined(SOURCE_HEOS)
    g_otherAt = 0;   // the list's two sides swap at once
#endif
    switchTo(g_chooser.active());
}

// Hands the snapshot to the source the chooser picked.
void switchTo(sourcechoice::Active active) {
    using sourcechoice::Active;
    if (active != Active::Heos) g_wantedZone = "";
    if (board::HAS_QUEUE) g_source->queueClosed();   // the next one follows it if the screen is open
#if defined(SOURCE_ROON)
    if (active == Active::Direct) {
        g_source = &g_direct;
        g_direct.bringForward();
    }
#endif
#if defined(SOURCE_HEOS)
    if (active == Active::Heos) {
        g_source = &g_heos;
        g_heos.bringForward();
    }
#endif
    if (active == Active::Companion) {
        g_source = &g_companion;
        internal::publishServer(g_companion.url());
        g_companion.zoneSelectionChanged();   // ask for what is playing at once
    }
    Serial.printf("[net] auto: playing through the %s\n",
                  active == Active::Direct ? "server" : active == Active::Heos ? "hi-fi" : "companion");
#if BOARD_HAS_QUEUE || BOARD_HAS_GROUPING
    bool can = active != Active::Looking && g_source->caps().queueAndGrouping;
    update([&](Snapshot &s) { s.canQueueAndGroup = can; });
#endif
}

#if defined(SOURCE_HEOS)
// What the music server's zones hold, for the HEOS source to tell the server's own stream on a
// player from another source (heos::fromServer), and the "follow the TV" setting. Every 2 s:
// building the server's zone list each loop would cost for nothing.
uint32_t g_filterAt = 0;
void refreshHeosFilter(uint32_t now) {
    if (g_filterAt && now - g_filterAt < 2000) return;
    g_filterAt = now ? now : 1;
    std::vector<heos::ServerTrack> tracks;
    if (Source *music = musicSide())
        if (auto zones = music->zoneList())
            for (const ZoneInfo &z : *zones)
                if (z.title.length()) tracks.push_back({z.title, z.artist});
    g_heos.setFilter(std::move(tracks), settings::hifiInputs());
}
#endif

#if defined(SOURCE_HEOS)
// A source chosen by hand (server or companion) never follows the hi-fi: when the zone shown is
// silent while its box plays something else, the header says so with an icon, and a tap offers
// Automatic (2026-12-17: the VIEWE, left on "directly", showed nothing of the DNP's Spotify).
// The hi-fi is watched quietly, as Auto does behind the server; every 2 s is plenty for an icon.
uint32_t g_boxCheckedAt = 0;
void watchBoxBehindFixedSource(uint32_t now) {
    tendHeosQuietly(now);
    refreshHeosFilter(now);
    if (g_boxCheckedAt && now - g_boxCheckedAt < 2000) return;
    g_boxCheckedAt = now ? now : 1;
    xSemaphoreTake(g_lock, portMAX_DELAY);
    String zoneId = g_snap.zoneId, had = g_snap.boxElsewhere;
    xSemaphoreGive(g_lock);
    String device = boxPlaying(zoneId).device;   // "" while no zone is shown (a zone change)
    if (device == had) return;
    if (device.length())
        Serial.printf("[net] zone %s is silent and its hi-fi plays something else: %s (icon on)\n", zoneId.c_str(),
                      device.c_str());
    else
        Serial.printf("[net] hi-fi icon off\n");
    update([&](Snapshot &s) { s.boxElsewhere = device; });
}
#endif

bool chooseSource(uint32_t now) {
    using sourcechoice::Active;
    if (settings::source() != settings::SourceKind::Auto) {
#if defined(SOURCE_HEOS)
        if (settings::source() != settings::SourceKind::Heos) watchBoxBehindFixedSource(now);
#endif
        return true;
    }
    Active was = g_chooser.active();
    Active music = g_chooser.music();
    sourcechoice::Seen seen;
#if defined(SOURCE_ROON)
    if (was != Active::Direct) quietly([&] { g_direct.connect(now); });
    seen.server = g_direct.serverFound();
    seen.approved = g_direct.ready();
    seen.waiting = g_direct.awaitingApproval();
#endif
    // A companion counts only once it hands over its zones: one announced on the network may run
    // as a lyrics server only (ROON_ENABLED=false, what the docs suggest next to a direct panel),
    // and answers /api/roon/zones with 503 - picking it would play nothing (2026-12-03).
    if (was == Active::Companion) {
        seen.companion = g_companion.ready();
    } else if (music == Active::Direct && seen.approved) {
        g_companionCheckedAt = 0;   // not needed while the server plays
        g_companionAnswers = false;
    } else {
        if (!g_companionCheckedAt || now - g_companionCheckedAt >= COMPANION_CHECK_MS) {
            g_companionCheckedAt = now ? now : 1;
            quietly([&] {
                g_companionAnswers = (g_companion.ready() || g_companion.connect(now)) && g_companion.refreshZones();
            });
        }
        seen.companion = g_companionAnswers;
    }
    // Whether the music source plays, from the side the chooser is at underneath the hi-fi. The
    // server is pushed to (its zones stay current while it is asked quietly); the companion was
    // just polled above when it is not the source in use.
    if (music == Active::Companion) seen.playing = g_companion.anyZonePlaying();
#if defined(SOURCE_ROON)
    if (music == Active::Direct) seen.playing = g_direct.anyZonePlaying();
#endif
#if defined(SOURCE_HEOS)
    if (was != Active::Heos) tendHeosQuietly(now);
    refreshHeosFilter(now);
    seen.heos = g_heos.ready();
    seen.heosPlaying = g_heos.anyZonePlaying();
#endif
    Active active = g_chooser.step(seen, millis());
    publishOtherSide(active, now);

    settings::Settings st = settings::get();
    // Lyrics come from a companion when the lyrics ladder found one on the network (lyrics_ladder.h:
    // it comes before any typed fallback), whether or not that companion can play music - one
    // running as a lyrics server only does not count as a source but still gives the words.
    bool companionLyrics = st.lyricsUrl != "none" &&
                           lyricsrc::companionInfo().state == lyricsrc::CompanionInfo::State::Found;
    char line[200];
    sourcechoice::describe(g_chooser, seen, companionLyrics, displayName().c_str(), line, sizeof line);
    if (g_sourceLine != line) {
        g_sourceLine = line;
        Serial.printf("[net] auto: %s\n", line);
        bool hint = g_chooser.awaitingApproval();
        update([&](Snapshot &s) {
            s.sourceNote = line;
            s.pairingHint = hint ? line : "";
        });
    }
    if (active != was) switchTo(active);
    g_probing = active == Active::Looking;
    if (g_probing) {
        g_probing = false;   // the chooser's own line goes through
        internal::setPhase(Phase::Discovering, line);
        g_probing = true;
        return false;
    }
    return true;
}
}  // namespace

void begin() {
    settings::Settings st = settings::get();
    g_chooser = sourcechoice::Chooser(st.source, st.serverToken.length() > 0);
    g_probing = st.source == settings::SourceKind::Auto;
#if defined(SOURCE_ROON)
    if (st.source == settings::SourceKind::Direct) g_source = &g_direct;
#endif
#if defined(SOURCE_HEOS)
    if (st.source == settings::SourceKind::Heos) g_source = &g_heos;
#endif
    Serial.printf("[net] source: %s\n", g_probing ? "auto, looking for both" : g_source->name());
#if BOARD_HAS_QUEUE || BOARD_HAS_GROUPING
    g_snap.canQueueAndGroup = !g_probing && g_source->caps().queueAndGrouping;   // no other task reads it yet
#endif
    g_coverQueue = xQueueCreate(1, sizeof(CoverRequest));
    xTaskCreatePinnedToCore(coverTask, "cover", 8192, nullptr, 1, nullptr, 0);
    ota::begin();
    webupdate::begin();
    g_lock = xSemaphoreCreateMutex();
    g_commands = xQueueCreate(8, sizeof(Command));
    uint8_t mac[6] = {0};
    baseMac(mac);
    char suffix[5];
    snprintf(suffix, sizeof suffix, "%02X%02X", mac[4], mac[5]);
    g_apSsid = String("TFT-Panel-") + suffix;
    g_apPass = settings::get().apPass;   // settings::begin() must run first
    // Core 0 next to the Wi-Fi stack; LVGL runs in loop() on core 1.
    xTaskCreatePinnedToCore(task, "net", 12288, nullptr, 3, nullptr, 0);
}

uint32_t version() { return g_version; }

Snapshot snapshot() {
    xSemaphoreTake(g_lock, portMAX_DELAY);
    Snapshot copy = g_snap;
    xSemaphoreGive(g_lock);
    return copy;
}

void openPortal() { g_portalRequested = true; }
void relookupLyrics() { g_relookup = true; }
void requestScan() { g_scanRequested = true; }
void reconnect() { g_reconnectRequested = true; }
void pause(bool on) { g_paused = on; }

namespace {
void enqueue(CmdType type, const char *arg, int8_t direction, float value = 0) {
    Command c{};
    c.type = type;
    c.direction = direction;
    c.value = value;
    if (strlcpy(c.arg, arg ? arg : "", sizeof c.arg) >= sizeof c.arg)
        Serial.printf("[net] WARNING: command text cut to %u characters\n", (unsigned)(sizeof c.arg - 1));
    if (xQueueSend(g_commands, &c, 0) != pdTRUE) Serial.println("[net] WARNING: command queue full, command dropped");
}
}  // namespace

void control(const char *action) { enqueue(CmdType::Control, action, 0); }
void volumeStep(int direction, const char *outputId) { enqueue(CmdType::Volume, outputId, direction > 0 ? 1 : -1); }
void selectZone(const String &zoneId) { enqueue(CmdType::Zone, zoneId.c_str(), 0); }
void selectOtherZone(const String &zoneId) { enqueue(CmdType::Zone, zoneId.c_str(), 1); }
void volumeSet(float value, const char *outputId) { enqueue(CmdType::VolumeSet, outputId, 0, value); }
void mute(bool on, const char *outputId) { enqueue(CmdType::Mute, outputId, on ? 1 : 0); }
void sleepTimer(uint32_t minutes, bool finishSong) {
    enqueue(CmdType::SleepTimer, nullptr, finishSong ? 1 : 0, (float)minutes);
}
void sleepExtend(uint32_t minutes) { enqueue(CmdType::SleepTimer, "extend", 0, (float)minutes); }
void sleepFinishSong(bool on) { enqueue(CmdType::SleepTimer, "song", on ? 1 : 0, 0); }
void wakeNow() { enqueue(CmdType::SleepTimer, "wake-now", 0, 0); }
void wakeStop() { enqueue(CmdType::SleepTimer, "wake-stop", 0, 0); }
void setOffset(int32_t ms) { enqueue(CmdType::Offset, nullptr, 0, (float)ms); }
void seek(int32_t ms) { enqueue(CmdType::Seek, nullptr, 0, (float)ms); }
void library(LibOp op, int index, const String &text) {
    if (board::HAS_LIBRARY) enqueue(CmdType::Library, text.c_str(), (int8_t)op, (float)index);
}
#if BOARD_HAS_GROUPING
void groupZone(const String &zoneId, const String &hostId) {
    bool join = hostId.length() > 0;
    enqueue(CmdType::Group, (join ? hostId + "\n" + zoneId : zoneId).c_str(), join ? 1 : 0);
}
void transferZone(const String &fromId, const String &toId) {
    enqueue(CmdType::Transfer, (fromId + "\n" + toId).c_str(), 0);
}
#endif
void queue(QueueOp op, uint32_t itemId) {   // in the text: a float cannot hold every uint32
    if (board::HAS_QUEUE) enqueue(CmdType::Queue, String(itemId).c_str(), (int8_t)op, 0);
}

}  // namespace net
