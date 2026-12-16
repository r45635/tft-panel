#include "showcase.h"

#include "../board/board_pins.h"
#include "../layout.h"

#include <esp_heap_caps.h>

#include <cmath>

#include "../net/source_choice.h"
#include "cover.h"

namespace showcase {
namespace {
const char *const PANEL_NAME = "TFT Panel A1B2";   // invented: a real name carries two MAC bytes

// Original lyrics written for the showcase (no rights attached), timed every ~4.6 s.
const char *const LINES[] = {
    "City lights are falling slowly, one by one",
    "Every window tells a story of someone",
    "We were driving through the static of the rain",
    "Singing louder than the thunder and the train",
    "Hold on, the night is young and so are we",
    "Neon autumn written on the sky for you and me",
    "Turn the radio up and let the city sing",
    "Every heartbeat is a promise of the spring",
    "Café lights on the corner, déjà vu",
    "Every song I ever loved was about you",
    "And the streets keep the rhythm of our feet",
    "Like a chorus that the morning can't repeat",
    "So we follow every echo down the line",
    "All the colours of the evening turn to gold, and for a moment everything is fine",
    "Neon autumn, neon autumn, stay a while",
    "Paint the windows with the shadow of your smile",
    "When the last train leaves the station after two",
    "I'll be humming every word I wrote for you",
    "Hold on, the night is young and so are we",
    "Neon autumn written on the sky for you and me",
    "Turn the radio up and let the city sing",
    "Every heartbeat is a promise of the spring",
    "City lights are fading slowly, one by one",
    "And the night becomes the morning, and we're done",
};
constexpr int LINE_COUNT = sizeof LINES / sizeof LINES[0];
constexpr int32_t FIRST_LINE_MS = 12000, LINE_STEP_MS = 4600;

std::shared_ptr<const lyrics::Lyrics> makeLyrics() {
    auto l = std::make_shared<lyrics::Lyrics>();
    l->synced = true;
    for (int i = 0; i < LINE_COUNT; i++) l->lines.push_back({FIRST_LINE_MS + i * LINE_STEP_MS, LINES[i]});
    return l;
}

float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }

// A retro sunset: violet to orange sky, a striped sun with a soft glow, a dark horizon.
void paintArt(uint8_t *rgb, int n) {
    const float cx = n * 0.5f, cy = n * 0.58f, r = n * 0.27f;
    for (int y = 0; y < n; y++)
        for (int x = 0; x < n; x++) {
            float t = (float)y / n;
            float R = 28 + (242 - 28) * t, G = 14 + (96 - 14) * t * t, B = 58 + (70 - 58) * t;
            float dx = x - cx, dy = y - cy, d = sqrtf(dx * dx + dy * dy);
            float glow = clamp01(1.0f - (d - r) / (n * 0.35f)) * 0.55f;
            R += (255 - R) * glow * 0.6f, G += (170 - G) * glow * 0.5f, B += (120 - B) * glow * 0.3f;
            if (d < r) {
                float k = (y - (cy - r)) / (2 * r);   // 0 top .. 1 bottom of the sun
                float sr = 255, sg = 214 - 120 * k, sb = 92 - 40 * k;
                // Horizontal cut-outs, thicker towards the bottom.
                int stripe = (int)((y - cy) / (n * 0.035f));
                bool cut = y > cy && (stripe % 2 == 1) && ((y - cy) / r) > 0.15f;
                if (!cut) R = sr, G = sg, B = sb;
            }
            if (y > n * 0.78f) {   // horizon with a faint grid
                float h = (y - n * 0.78f) / (n * 0.22f);
                R = 24 + 30 * (1 - h), G = 10 + 12 * (1 - h), B = 48 + 30 * (1 - h);
                bool grid = ((int)(y * 1.0f) % 12 == 0) || (abs((int)((x - cx) / (1 + h * 4))) % 22 == 0);
                if (grid) R = 255, G = 92, B = 160;
            }
            uint8_t *p = rgb + ((size_t)y * n + x) * 3;
            p[0] = (uint8_t)R, p[1] = (uint8_t)G, p[2] = (uint8_t)B;
        }
}

cover::Cover g_cover;   // built once (generated art + the normal cover pipeline)

}  // namespace

bool g_groupVolume = false;
void groupVolume(bool on) { g_groupVolume = on; }
bool g_sleepTimer = false;
void sleepTimer(bool on) { g_sleepTimer = on; }
bool g_hifiZones = false;
void hifiZones(bool on) { g_hifiZones = on; }

net::Snapshot make(int32_t positionMs) {
    net::Snapshot s;
    s.phase = net::Phase::Playing;
    s.status = "Playing";
    s.staIp = "192.168.1.42";
    s.companion = "http://textfromtrack.local:3888";
    s.zoneId = "zone-living";
    s.zoneName = "Living Room";
    s.zonePinned = false;
    s.state = "playing";
    s.title = "Neon Autumn";
    s.artist = "The Demo Lights";
    s.album = "Night Drive";
    s.durationMs = 234000;
    s.canPlay = s.canPause = s.canNext = s.canPrevious = s.canSeek = true;
    net::OutputInfo o;
    o.id = "out-living";
    o.name = "Living Room";
    o.volumeType = "number";
    o.value = 42;
    o.min = 0;
    o.max = 100;
    o.step = 1;
    s.outputs.push_back(o);
    if (g_groupVolume) {   // a second output with its own scale and its own mute
        net::OutputInfo amp;
        amp.id = "out-kitchen";
        amp.name = "Kitchen";
        amp.volumeType = "db";
        amp.value = -23.5f;
        amp.min = -80;
        amp.max = 0;
        amp.step = 0.5f;
        amp.muted = true;
        s.outputs.push_back(amp);
        s.zoneName = "Living Room + 1";
    }
    if (g_sleepTimer) {
        s.sleepSet = true;
        s.sleepFinishSong = false;
        s.sleepEndsAtMs = millis() + 23 * 60000u - 30000u;   // reads "23 min"
        s.sleepFromMs = s.sleepEndsAtMs - 30 * 60000u;            // a 30 min timer, 7 min gone
    }
    auto zones = std::make_shared<std::vector<net::ZoneInfo>>();
    zones->push_back({"zone-living", "Living Room", "playing", "Neon Autumn", "The Demo Lights"});
    zones->push_back({"zone-kitchen", "Kitchen", "paused", "Morning Coffee", "Sunday Club"});
    zones->push_back({"zone-office", "Office", "stopped", "", ""});
    zones->push_back({"zone-garden", "Garden", "stopped", "", ""});
#if BOARD_HAS_GROUPING
    {   // Kitchen is a group of two outputs: the picker offers "Ungroup". The garden's speaker is
        // another kind of device the server says the living room cannot group with: no "+ Add".
        (*zones)[1].name = "Kitchen + 1";   // the server's name for a group; the picker shows:
        (*zones)[1].outputNames = "Kitchen + Dining Room";
        const char *outputs[][2] = {{"out-living"}, {"out-kitchen", "out-dining"}, {"out-office"}, {"out-garden"}};
        for (size_t i = 0; i < zones->size(); i++)
            for (const char *o : outputs[i])
                if (o) (*zones)[i].outputIds.push_back(o);
        (*zones)[0].groupable = "out-living out-kitchen out-dining out-office";
        (*zones)[0].groupableKnown = true;
    }
#endif
    s.zones = zones;
    s.zonesSerial = 1;
    if (g_hifiZones) {   // two players, one of them playing what the server cannot see
        auto players = std::make_shared<std::vector<net::ZoneInfo>>();
        players->push_back({"-1001", "Living Room", "stopped", "", ""});
        players->push_back({"-1002", "Bedroom Speaker", "playing", "Paper Harbour", "Low Tide Choir"});
        players->back().via = "Spotify";
        s.otherZones = players;
        s.zonesHeading = "Music server";
        s.otherHeading = "Other sources: Spotify, AirPlay, TV...";
    }
    // Two HEOS players named like their zones (src/net/hifi.h guesses the match): the zone list
    // shows a power button on those rows, the sleep timer page its "turn the hi-fi off" row.
    s.hifi = {{"Living Room", 1}, {"Garden", 0}};
    s.hifiSerial = 1;
#if BOARD_HAS_QUEUE || BOARD_HAS_GROUPING
    s.canQueueAndGroup = true;
#endif
    if (!g_cover.big) {
        const int n = net::COVER_BIG_PX;
        uint8_t *rgb = (uint8_t *)heap_caps_malloc((size_t)n * n * 3, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (rgb) {
            paintArt(rgb, n);
            String err;
            cover::buildFromRgb(rgb, n, n, net::COVER_THUMB_PX, true, layout::SCREEN_W, layout::SCREEN_H, g_cover, err);
            heap_caps_free(rgb);
        }
    }
    s.bigCover = g_cover.big;
    s.thumb = g_cover.thumb;
    s.backdrop = g_cover.backdrop;
    s.coverSerial = 0x5C0;
    s.positionMs = positionMs;
    s.positionAtMs = millis();
    s.positionUncertaintyMs = 36;
    s.lyricsStatus = net::LyricsStatus::Found;
    s.lyricsSerial = 0x5C0;
    s.offsetMs = 0;
    s.lyrics = makeLyrics();
    s.lyricsSource = "showcase";
    return s;
}

void fakePortal(net::Snapshot &s) {
    s.portalActive = true;
    s.phase = net::Phase::Setup;
    s.status = "Wi-Fi not set up: join the panel's network to configure it";
    s.apSsid = "TFT-Panel-A1B2";
    s.apPass = "demo-setup-7";
    s.apIp = "192.168.4.1";
}

void fakePairingHint(net::Snapshot &s) {
    sourcechoice::Seen seen;
    seen.companion = seen.server = seen.waiting = true;
    sourcechoice::Chooser c(settings::SourceKind::Auto, false);
    c.step(seen, 1000);
    char line[200];
    sourcechoice::describe(c, seen, true, PANEL_NAME, line, sizeof line);
    s.sourceNote = s.pairingHint = line;
}

void fakeSearching(net::Snapshot &s, const String &screen) {
    s.portalActive = false;
#if BOARD_HAS_QUEUE || BOARD_HAS_GROUPING
    s.canQueueAndGroup = false;   // still looking: no source in use yet
#endif
    sourcechoice::Seen seen;
    seen.companion = screen == "found-companion";
    sourcechoice::Chooser looking(settings::SourceKind::Auto, true);   // paired before: waits on a companion
    looking.step(seen, 1000);
    char line[200];
    sourcechoice::describe(looking, seen, false, PANEL_NAME, line, sizeof line);
    s.phase = net::Phase::Discovering;
    s.status = line;
    if (screen == "pairing") {   // the direct source's line, with an invented server and panel
        s.phase = net::Phase::Pairing;
        s.status = String("Found the music server \"Living Room\". One step left: in its Settings > Extensions, "
                          "enable \"") + PANEL_NAME + "\"";
    }
    s.state = "";
    s.title = s.artist = s.album = s.zoneName = "";
    s.lyricsStatus = net::LyricsStatus::None;
    s.lyrics.reset();
    s.lyricsSerial++;
    s.durationMs = 0;
    s.positionMs = 0;
    s.outputs.clear();
    s.bigCover.reset();
    s.thumb.reset();
    s.backdrop.reset();
    s.coverSerial++;
}

}  // namespace showcase
