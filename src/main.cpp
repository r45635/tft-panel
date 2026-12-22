// TFT Panel — touch display client of the TextFromTrack Companion.
// Phase 1: Wi-Fi setup portal, companion discovery, synced lyrics.
#include <Arduino.h>
#include <WiFi.h>
#include <lvgl.h>
#include <mbedtls/base64.h>
#include <esp_system.h>

#include "app/bringup_screen.h"
#include "app/fonts.h"
#include "app/i18n.h"
#include "app/settings_screen.h"
#include "app/ui.h"
#include "version.h"
#include "net/lyrics_device.h"
#include "net/ota.h"
#include "net/web_update.h"
#include "board/board.h"
#include "board/board_pins.h"
#include "net/net.h"
#include "net/wake_alarm.h"
#include "net/hifi.h"
#include "net/lyrics_source.h"
#include "net/news.h"
#include "net/weather.h"
#include "net/settings.h"

namespace {

// Digits only (a decimal point allowed once): what a console number must look like, since
// String::toInt() of a typo is 0 and would read as a real request.
bool isNumber(const String &t) {
    if (!t.length()) return false;
    bool dot = false;
    for (char c : t) {
        if (c == '.' && !dot) dot = true;
        else if (c < '0' || c > '9') return false;
    }
    return true;
}

bool g_ok = false;
bool g_bringup = false;
String g_line;

// Why the chip last started, in a word: after a freeze nobody watched (the Waveshare went silent,
// console and Wi-Fi, then came back; 2026-12-15), this is what tells a crash from a power cut.
const char *resetReasonName(esp_reset_reason_t r) {
    switch (r) {
    case ESP_RST_POWERON: return "power on";
    case ESP_RST_EXT: return "reset pin";
    case ESP_RST_SW: return "restart";
    case ESP_RST_PANIC: return "crash (panic)";
    case ESP_RST_INT_WDT: return "interrupt watchdog";
    case ESP_RST_TASK_WDT: return "task watchdog";
    case ESP_RST_WDT: return "watchdog";
    case ESP_RST_DEEPSLEEP: return "deep sleep";
    case ESP_RST_BROWNOUT: return "brownout";
    case ESP_RST_SDIO: return "SDIO";
    case ESP_RST_USB: return "USB";
    case ESP_RST_JTAG: return "JTAG";
    case ESP_RST_PWR_GLITCH: return "power glitch";
    case ESP_RST_CPU_LOCKUP: return "CPU lockup";
    default: return "unknown";
    }
}

void printStatus() {
    net::Snapshot s = net::snapshot();
    settings::Settings st = settings::get();
    const board::Info &info = board::info();
    ota::Status o = ota::status();
    Serial.printf("[status] firmware %s (update: %s%s%s%s), %s\n", FW_VERSION, ota::stateName(o.state),
                  o.latest.length() ? ", latest " : "", o.latest.c_str(),
                  o.error.length() ? (", " + o.error).c_str() : "", s.status.c_str());
    uint32_t up = millis() / 1000;
    Serial.printf("[status] up %lu d %02lu:%02lu:%02lu, last start: %s\n", (unsigned long)(up / 86400),
                  (unsigned long)(up / 3600 % 24), (unsigned long)(up / 60 % 60), (unsigned long)(up % 60),
                  resetReasonName(esp_reset_reason()));
    Serial.printf("[status] wifi ssid=\"%s\" ip=%s dns=%s,%s portal=%d ap=\"%s\"\n", st.wifiSsid.c_str(), s.staIp.c_str(),
                  WiFi.dnsIP(0).toString().c_str(), WiFi.dnsIP(1).toString().c_str(), s.portalActive, s.apSsid.c_str());
    // Each mode is asked about its own credential and its own address. Printing the companion's
    // bearer token in direct mode read "token=none" on a panel that was paired and playing, which
    // is exactly the line someone trusts while diagnosing (2026-11-19). Auto can use either, so it
    // prints both credentials (set or not, never their value).
    settings::SourceKind kind = settings::source();
    const char *pairing = st.serverToken.length() ? "saved for " : "none yet (enable the panel in the server's extensions)";
    const char *pairedId = st.serverToken.length() ? st.serverId.c_str() : "";
    if (kind == settings::SourceKind::Direct)
        Serial.printf("[status] source=direct server=%s (%s) pairing=%s%s\n", s.companion.c_str(),
                      st.serverHost.length() ? "manual" : "discovered", pairing, pairedId);
    else if (kind == settings::SourceKind::Heos)
        Serial.printf("[status] source=heos player=%s\n", s.companion.c_str());
    else if (kind == settings::SourceKind::Companion)
        Serial.printf("[status] source=companion server=%s (%s) token=%s\n", s.companion.c_str(),
                      st.companionUrl.length() ? "manual" : "mDNS", st.accessToken.length() ? "set" : "none");
    else
        Serial.printf("[status] source=auto in use=%s pairing=%s%s companion token=%s\n", s.companion.c_str(), pairing,
                      pairedId, st.accessToken.length() ? "set" : "none");
    if (s.sourceNote.length()) Serial.printf("[status] auto: %s\n", s.sourceNote.c_str());
    // The id as well as the name: `zone <id>` is the only way to pin one without the touch
    // screen, and nothing else prints it.
    Serial.printf("[status] zone=\"%s\" (%s) %s state=%s track=\"%s - %s\" pos=%d/%u ms\n", s.zoneName.c_str(),
                  s.zoneId.c_str(), s.zonePinned ? "pinned" : "auto", s.state.c_str(),
                  s.artist.c_str(), s.title.c_str(),
                  (int)s.positionAt(millis()), (unsigned)s.durationMs);
    for (const net::OutputInfo &o : s.outputs)
        Serial.printf("[status] output \"%s\" volume %s %.1f (%.1f to %.1f, step %.1f)%s\n", o.name.c_str(),
                      o.volumeType.length() ? o.volumeType.c_str() : "none", o.value, o.min, o.max, o.step,
                      o.muted ? " muted" : "");
    Serial.printf("[status] lyrics status=%d lines=%u synced=%d offset=%d lead=%d source=%s clock window=%d ms\n",
                  (int)s.lyricsStatus, s.lyrics ? (unsigned)s.lyrics->lines.size() : 0u, s.lyrics ? s.lyrics->synced : 0,
                  (int)s.offsetMs, (int)settings::leadMs(), s.lyricsSource.c_str(), (int)s.positionUncertaintyMs);
    {
        // The ladder as it stands: what is typed, and what the last look for a companion found.
        net::lyricsrc::CompanionInfo ci = net::lyricsrc::companionInfo();
        Serial.printf("[status] lyrics ladder: fallback=%s companion=%s%s%s\n",
                      st.lyricsUrl.length() ? st.lyricsUrl.c_str() : "(none typed)",
                      ci.state == net::lyricsrc::CompanionInfo::State::Found ? ci.url.c_str()
                      : ci.state == net::lyricsrc::CompanionInfo::State::NotFound ? "none on the network" : "not looked for yet",
                      ci.version.length() ? " v" : "", ci.version.c_str());
    }
    if (s.weather.valid || s.weather.problem.length() || s.news.length() || s.newsProblem.length()) {
        Serial.printf("[status] weather %s\n",
                      s.weather.valid ? (s.weather.place + " " + String((int)s.weather.tempC) + " C, " +
                                         net::weather::describe(s.weather.code, i18n::Lang::En) + ", today " +
                                         String((int)s.weather.minC) + " to " + String((int)s.weather.maxC))
                                            .c_str()
                      : s.weather.problem.length() ? s.weather.problem.c_str()
                                                   : "off");
        Serial.printf("[status] news %s\n", s.news.length()           ? s.news.substring(0, 120).c_str()
                                            : s.newsProblem.length() ? s.newsProblem.c_str()
                                                                     : "off");
    }
    Serial.printf("[status] screen %s, view %s (saved %s), backdrop=%d scroll=%d sleep=%d min, brightness %d %%, "
                  "warmth %d %%\n", ui::screenState(), ui::viewName(),
                  settings::view() >= 2 ? "clock" : settings::view() == 1 ? "cover" : "lyrics",
                  settings::backdrop(), settings::scroll(), (int)settings::sleepMin(), (int)settings::brightness(),
                  (int)settings::warmth());
    Serial.printf("[status] night screen %s; sleep timer last %u min, no light %s; wake-up %s %u:%02u %s\n",
                  settings::nightFrom() < 0 ? "off" : (String("from ") + settings::nightFrom() + ":00 to 7:00").c_str(),
                  (unsigned)settings::timerLast(), settings::timerDark() ? "on" : "off",
                  settings::wakeOn() ? "on" : "off", (unsigned)(settings::wakeMinute() / 60),
                  (unsigned)(settings::wakeMinute() % 60), net::wake::daysText(settings::wakeDays()));
    if (s.sleepSet)
        Serial.printf("[status] sleep timer: %s%s\n", s.sleepText(millis()).c_str(),
                      s.sleepFinishSong && !s.sleepWaitsSong && !s.sleepPausing ? ", then the song finishes" : "");
    time_t now = time(nullptr);
    struct tm lt;
    localtime_r(&now, &lt);
    char when[32];
    strftime(when, sizeof when, "%Y-%m-%d %H:%M:%S", &lt);
    Serial.printf("[status] local time %s (%s), clock %s\n", lt.tm_year + 1900 >= 2025 ? when : "not set yet",
                  settings::tz().c_str(), settings::clock() ? "on" : "off");
    if (String v = board::hardwareVerdict(); v.length())
        Serial.printf("[status] WRONG BOARD: %s\n", v.c_str());
    Serial.printf("[status] touch=%d heap int %u KB (min %u) psram %u KB\n", info.touch,
                  (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024),
                  (unsigned)(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL) / 1024),
                  (unsigned)(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024));
}

// Dumps the framebuffer as base64 lines "~..." of RLE pairs (u16 count, u16 RGB565, little
// endian), between "[shot] begin W H" and "[shot] end <pairs>". Each line is one write so
// the net task's logs never land inside one. Decoder: tools/screenshot.py.
void screenshot() {
    const uint16_t *fb = board::frameBuffer();
    if (!fb) {
        Serial.println("[shot] ERROR: no framebuffer");
        return;
    }
    const int n = board::LCD_H_RES * board::LCD_V_RES;
    Serial.printf("[shot] begin %d %d\n", board::LCD_H_RES, board::LCD_V_RES);
    uint8_t raw[192];   // 48 pairs → 256 base64 chars
    size_t used = 0;
    uint32_t pairs = 0;
    char line[300];
    auto flush = [&]() {
        size_t olen = 0;
        line[0] = '~';
        mbedtls_base64_encode((unsigned char *)line + 1, sizeof line - 3, &olen, raw, used);
        line[1 + olen] = '\n';
        Serial.write((const uint8_t *)line, olen + 2);
        used = 0;
    };
    for (int i = 0; i < n;) {
        uint16_t px = fb[i];
        uint16_t run = 1;
        while (i + run < n && fb[i + run] == px && run < 0xFFFF) run++;
        raw[used++] = run & 0xFF;
        raw[used++] = run >> 8;
        raw[used++] = px & 0xFF;
        raw[used++] = px >> 8;
        pairs++;
        i += run;
        if (used == sizeof raw) flush();
    }
    if (used) flush();
    Serial.printf("[shot] end %u\n", (unsigned)pairs);
}

void help() {
    Serial.println("[cmd] status | portal | wifi <ssid> [password] | forget-wifi | companion <http://host:port>|auto");
    Serial.println("[cmd] source auto|companion|direct | server <host:port>|auto | lyrics auto|<url>|none|link | lyrics-token <t>|none | forget-pairing");
    Serial.println("[cmd] weather <town>|none | news <rss url>|none");
    Serial.println("[cmd] token <token>|none | zone <zone_id>|auto|pick <name> | control play|pause|playpause|next|previous | seek <s> | lead <ms> | backdrop on|off | scroll on|off | sleep <min>|off | volume <0-100>|-|+ | timer <min> [now|song]|+<min>|again|dark on|off|hifi on|off|off | zones | transfer <zone> | hifi [scan|link <zone> = <player>|unlink <zone>|on|off <zone>|inputs on|off] | wake HH:MM [once|daily|weekdays|weekends]|on|off|skip|unskip|music <name>|none|radio <url>|none|now|stop|level [reset] | night <hour>|off | view lyrics|cover|clock | ota check|install | settings [close|qr] | tz <POSIX TZ>|default | lang en|fr | warmth <0-100> | colours | backlight <0-100> | demo [off|pos <ms>|manual on|off|slide <%>] | show <screen>|none | shots on|off | screenshot | lib ... | touchdiag | erase-all | bringup | restart");
}

// The zone called `name` (as `zones` lists it, case and spaces aside), or null.
const net::ZoneInfo *zoneNamed(const net::Snapshot &s, const String &name) {
    if (!s.zones) return nullptr;
    for (const net::ZoneInfo &z : *s.zones)
        if (net::hifi::sameName(z.name, name)) return &z;
    return nullptr;
}

// The zones the music server offers, their outputs and the hi-fi linked to each.
void printZones() {
    net::Snapshot s = net::snapshot();
    if (!s.zones || s.zones->empty()) {
        Serial.println("[cmd] no zone yet");
        return;
    }
    std::vector<net::hifi::Link> links = net::hifi::parseLinks(settings::hifiLinks());
    if (s.zonesHeading.length()) Serial.printf("[cmd] %s:\n", s.zonesHeading.c_str());
    for (const net::ZoneInfo &z : *s.zones) {
        String hifi = net::hifi::deviceForZone(links, z.outputIds, z.name, s.hifi);
        Serial.printf("[cmd] zone \"%s\" %s, %u output(s)%s%s%s%s%s\n", z.name.c_str(), z.state.c_str(),
                      (unsigned)z.outputIds.size(), z.outputNames.length() ? ": " : "", z.outputNames.c_str(),
                      z.id == s.zoneId ? ", followed" : "", hifi.length() ? ", hi-fi: " : "", hifi.c_str());
    }
    if (!s.otherZones || s.otherZones->empty()) return;
    Serial.printf("[cmd] %s (`zone pick <name>` moves there):\n", s.otherHeading.c_str());
    for (const net::ZoneInfo &z : *s.otherZones)
        Serial.printf("[cmd] zone \"%s\" %s%s%s\n", z.name.c_str(), z.state.c_str(), z.title.length() ? ", " : "",
                      z.title.c_str());
}

// zone pick <name>: what a tap on that row of the zone list does, on either side of it.
void pickZone(const String &name) {
    net::Snapshot s = net::snapshot();
    for (const net::ZoneInfo &z : s.zones ? *s.zones : std::vector<net::ZoneInfo>())
        if (z.name.equalsIgnoreCase(name)) {
            net::selectZone(z.id);
            Serial.printf("[cmd] zone \"%s\" picked\n", z.name.c_str());
            return;
        }
    for (const net::ZoneInfo &z : s.otherZones ? *s.otherZones : std::vector<net::ZoneInfo>())
        if (z.name.equalsIgnoreCase(name)) {
            net::selectOtherZone(z.id);
            Serial.printf("[cmd] zone \"%s\" picked, %s\n", z.name.c_str(), s.otherHeading.c_str());
            return;
        }
    Serial.printf("[cmd] no zone named \"%s\" (see `zones`)\n", name.c_str());
}

// hifi | hifi scan | hifi link <zone> = <player> | hifi unlink <zone> | hifi on|off <zone or player>
void hifiCommand(const String &arg) {
    net::Snapshot s = net::snapshot();
    std::vector<net::hifi::Link> links = net::hifi::parseLinks(settings::hifiLinks());
    if (arg == "inputs on" || arg == "inputs off") {
        settings::setHifiInputs(arg == "inputs on");
        Serial.printf("[cmd] a player's own inputs (the TV) %s for the automatic choice\n",
                      arg == "inputs on" ? "count as music" : "do not count");
    } else if (arg == "scan") {
        net::hifiScan();
        Serial.println("[cmd] looking for players; `hifi` in a few seconds lists them");
    } else if (arg.startsWith("link ") && arg.indexOf('=') > 0) {
        int eq = arg.indexOf('=');
        String zone = arg.substring(5, eq), dev = arg.substring(eq + 1);
        zone.trim();
        dev.trim();
        const net::ZoneInfo *z = zoneNamed(s, zone);
        String player;
        for (const net::HifiDevice &d : s.hifi)
            if (net::hifi::sameName(d.name, dev)) player = d.name;
        if (!z || z->outputIds.empty()) Serial.printf("[cmd] no zone \"%s\" (see `zones`)\n", zone.c_str());
        else if (!player.length()) Serial.printf("[cmd] no player \"%s\" (see `hifi`, after `hifi scan`)\n", dev.c_str());
        else {
            settings::setHifiLinks(net::hifi::formatLinks(net::hifi::withLink(links, z->outputIds[0], z->name, player)));
            Serial.printf("[cmd] \"%s\" now switches \"%s\" on and off\n", z->name.c_str(), player.c_str());
        }
    } else if (arg.startsWith("unlink ")) {
        String zone = arg.substring(7);
        zone.trim();
        bool found = false;
        for (const net::hifi::Link &l : links)
            if (net::hifi::sameName(l.outputName, zone)) {
                settings::setHifiLinks(net::hifi::formatLinks(net::hifi::withLink(links, l.outputId, l.outputName, "")));
                found = true;
                break;
            }
        Serial.printf(found ? "[cmd] \"%s\" unlinked\n" : "[cmd] \"%s\" has no hi-fi\n", zone.c_str());
    } else if (arg.startsWith("on ") || arg.startsWith("off ")) {
        bool on = arg.startsWith("on ");
        String name = arg.substring(on ? 3 : 4);
        name.trim();
        String player;
        if (const net::ZoneInfo *z = zoneNamed(s, name)) player = net::hifi::deviceForZone(links, z->outputIds, z->name, s.hifi);
        for (const net::HifiDevice &d : s.hifi)
            if (!player.length() && net::hifi::sameName(d.name, name)) player = d.name;
        if (!player.length()) Serial.printf("[cmd] no hi-fi for \"%s\"\n", name.c_str());
        else {
            net::hifiPower(player, on);
            Serial.printf("[cmd] %s: switching %s requested\n", player.c_str(), on ? "on" : "off");
        }
    } else if (!arg.length()) {
        if (s.hifi.empty()) Serial.println("[cmd] no player known yet: `hifi scan`");
        for (const net::HifiDevice &d : s.hifi)
            Serial.printf("[cmd] player \"%s\" %s\n", d.name.c_str(),
                          d.power == 1 ? "on" : d.power == 0 ? "standby" : "(power not asked)");
        for (const net::hifi::Link &l : links)
            Serial.printf("[cmd] link \"%s\" -> \"%s\"\n", l.outputName.c_str(), l.device.c_str());
        Serial.printf("[cmd] sleep timer switches the hi-fi off: %s\n", settings::timerHifiOff() ? "yes" : "no");
    } else {
        Serial.println("[cmd] hifi | hifi scan | hifi link <zone> = <player> | hifi unlink <zone> | hifi on|off <zone or player>");
    }
}

// Development console on the USB serial port (115200).
void handleCommand(String line) {
    line.trim();
    if (!line.length()) return;
    int sp = line.indexOf(' ');
    String cmd = sp < 0 ? line : line.substring(0, sp);
    String arg = sp < 0 ? "" : line.substring(sp + 1);
    arg.trim();

    if (cmd == "status") printStatus();
    else if (cmd == "zones") printZones();
    else if (cmd == "hifi") hifiCommand(arg);
    else if (cmd == "portal") net::openPortal();
    else if (cmd == "wifi" && arg.length()) {
        // The SSID may not contain spaces here; use the setup portal for those.
        int s2 = arg.indexOf(' ');
        settings::setWifi(s2 < 0 ? arg : arg.substring(0, s2), s2 < 0 ? "" : arg.substring(s2 + 1));
        net::reconnect();
        Serial.println("[cmd] Wi-Fi saved");
    } else if (cmd == "forget-wifi") {
        settings::forgetWifi();
        net::reconnect();
        Serial.println("[cmd] Wi-Fi forgotten");
    } else if (cmd == "source" && arg.length()) {
        settings::SourceKind kind = sourcechoice::parse(arg.c_str());
        settings::setSource(kind);
        Serial.printf("[cmd] source = %s, restarting\n", sourcechoice::name(kind));
        delay(300);
        board::restart();
    } else if (cmd == "server" && arg.length()) {
        settings::setServerHost(arg == "auto" ? "" : arg);
        Serial.printf("[cmd] music server = %s, restarting\n", arg.c_str());
        delay(300);
        board::restart();
    } else if (cmd == "lyrics" && arg == "link") {
        net::lyricsdevice::startLink();   // the net task prints the address and the code
        Serial.println("[cmd] asking TextFromTrack for a link code");
    } else if (cmd == "lyrics" && arg.length()) {
        settings::setLyricsUrl(arg == "auto" ? "" : arg);
        net::lyricsrc::forgetDiscovered();
        net::relookupLyrics();
        Serial.printf("[cmd] lyrics from %s\n", arg == "auto" ? "a companion on the network" : arg.c_str());
    } else if (cmd == "lyrics-token" && arg.length()) {
        settings::setLyricsToken(arg == "none" ? "" : arg);
        net::relookupLyrics();
        Serial.println("[cmd] lyrics token saved");
    } else if (cmd == "weather" && arg.length()) {
        settings::setWeatherPlace(arg == "none" ? "" : arg);
        net::weather::reset();
        Serial.printf("[cmd] weather for %s\n", arg.c_str());
    } else if (cmd == "news" && arg.length()) {
        settings::setNewsUrl(arg == "none" ? "" : arg);
        net::news::reset();
        Serial.printf("[cmd] news feed = %s\n", arg.c_str());
    } else if (cmd == "forget-pairing") {
        settings::forgetPairing();
        Serial.println("[cmd] pairing forgotten, restarting");
        delay(300);
        board::restart();
    } else if (cmd == "companion" && arg.length()) {
        settings::setCompanion(arg == "auto" ? "" : arg);
        net::reconnect();
        Serial.printf("[cmd] companion = %s\n", arg.c_str());
    } else if (cmd == "token" && arg.length()) {
        settings::setToken(arg == "none" ? "" : arg);
        Serial.println("[cmd] token saved");
    } else if (cmd == "zone" && arg.startsWith("pick ")) {
        String name = arg.substring(5);
        name.trim();
        pickZone(name);
    } else if (cmd == "zone" && arg.length()) {
        settings::setZone(arg == "auto" ? "" : arg);
        net::reconnect();
        Serial.printf("[cmd] zone = %s\n", arg.c_str());
    } else if (cmd == "control" && (arg == "play" || arg == "pause" || arg == "playpause" || arg == "next" || arg == "previous")) {
        // The transport buttons, for tests run from a shell: the same command the screen sends.
        net::control(arg.c_str());
        Serial.printf("[cmd] control %s\n", arg.c_str());
    } else if (cmd == "transfer" && arg.length()) {
        // "Play here" on the zone list, for tests run from a shell: the followed zone's music
        // moves to the zone named (as `zones` prints it), and the panel follows it there.
        net::Snapshot s = net::snapshot();
        const net::ZoneInfo *z = zoneNamed(s, arg);
        if (!z) Serial.printf("[cmd] no zone \"%s\" (see `zones`)\n", arg.c_str());
        else if (z->id == s.zoneId) Serial.println("[cmd] that is the zone followed");
        else {
            net::transferZone(s.zoneId, z->id);
            Serial.printf("[cmd] moving the music to \"%s\"\n", z->name.c_str());
        }
    } else if (cmd == "seek" && arg.length()) {
        // What a finger on the progress bar sends, for tests run from a shell: whole seconds.
        net::seek(arg.toInt() * 1000);
        Serial.printf("[cmd] seek %ld s\n", arg.toInt());
    } else if (cmd == "lead" && arg.length()) {
        settings::setLead(arg.toInt());
        Serial.printf("[cmd] lyrics lead = %d ms\n", (int)settings::leadMs());
    } else if (cmd == "touchdiag") {
        board::touchDiag();
    } else if (cmd == "backdrop" && arg.length()) {
        settings::setBackdrop(arg != "off");
        Serial.printf("[cmd] cover backdrop %s\n", settings::backdrop() ? "on" : "off");
    } else if (cmd == "scroll" && arg.length()) {
        settings::setScroll(arg != "off");
        Serial.printf("[cmd] lyrics scroll %s\n", settings::scroll() ? "on" : "off");
    } else if (cmd == "sleep" && arg.length()) {
        settings::setSleepMin(arg == "off" ? 0 : arg.toInt());
        if (settings::sleepMin()) Serial.printf("[cmd] backlight off after %d min without playback\n", (int)settings::sleepMin());
        else Serial.println("[cmd] backlight never turns off (still dims after 1 min)");
    } else if (cmd == "volume" && arg.length()) {   // volume <0-100> (percent of each output's range) | - | +
        if (arg == "-" || arg == "+") {
            net::volumeStep(arg == "+" ? 1 : -1);
        } else if (!isNumber(arg) || arg.toFloat() < 0 || arg.toFloat() > 100) {
            Serial.println("[cmd] volume takes 0-100 (percent of each output's range), - or +");
        } else {
            float pct = arg.toFloat() / 100.0f;
            for (const net::OutputInfo &o : net::snapshot().outputs)
                if (o.volumeType == "number" || o.volumeType == "db") {
                    float v = o.min + (o.max - o.min) * pct;
                    net::volumeSet(v, o.id.c_str());
                    Serial.printf("[cmd] volume %s -> %.1f\n", o.name.c_str(), v);
                }
        }
    } else if (cmd == "timer" && (arg == "hifi on" || arg == "hifi off")) {   // the "hi-fi off" preference
        settings::setTimerHifiOff(arg == "hifi on");
        Serial.printf("[cmd] timer: hi-fi off at the end %s\n", settings::timerHifiOff() ? "on" : "off");
    } else if (cmd == "timer" && (arg == "dark on" || arg == "dark off")) {   // the "no light" preference
        settings::setTimerDark(arg == "dark on");
        Serial.printf("[cmd] timer: no light %s\n", settings::timerDark() ? "on" : "off");
    } else if (cmd == "wake" && (arg == "level" || arg == "level reset")) {   // the remembered wake levels
        if (arg == "level reset") settings::setWakeLevels("");
        net::Snapshot s = net::snapshot();
        std::vector<net::wake::Level> levels = net::wake::parseLevels(settings::wakeLevels());
        if (levels.empty()) Serial.println("[cmd] no wake level yet: the next wake-up rises to the volume it finds");
        for (const net::wake::Level &l : levels) {
            String name = l.id;   // the output's name when the panel sees it, else its zone's
            bool named = false;
            for (const net::OutputInfo &o : s.outputs)
                if (o.id == l.id) { name = o.name; named = true; }
            if (!named && s.zones)
                for (const net::ZoneInfo &z : *s.zones)
                    for (const String &id : z.outputIds)
                        if (id == l.id) name = z.name;
            Serial.printf("[cmd] wake level \"%s\": %.1f\n", name.c_str(), l.value);
        }
    } else if (cmd == "wake") {   // wake HH:MM [once|daily|weekdays|weekends] | on | off | skip | unskip | now | stop
        uint8_t days = settings::wakeDays();
        String when = arg;
        if (arg.endsWith(" daily")) { days = net::wake::EVERY_DAY; when = arg.substring(0, arg.length() - 6); }
        else if (arg.endsWith(" weekdays")) { days = net::wake::WEEKDAYS; when = arg.substring(0, arg.length() - 9); }
        else if (arg.endsWith(" weekends")) { days = net::wake::WEEKENDS; when = arg.substring(0, arg.length() - 9); }
        else if (arg.endsWith(" once")) { days = net::wake::ONCE; when = arg.substring(0, arg.length() - 5); }
        int colon = when.indexOf(':');
        if (arg == "now") {
            net::wakeNow();
            Serial.println("[cmd] wake-up now requested");
        } else if (arg == "stop") {
            net::wakeStop();
            Serial.println("[cmd] wake-up stop requested");
        } else if (arg == "skip" || arg == "unskip") {
            settings::setWakeSkip(arg == "skip");
        } else if (arg.startsWith("music ")) {   // wake music <name>|none
            String m = arg.substring(6);
            m.trim();
            settings::setWakeMusic(m == "none" ? String() : m);
        } else if (arg.startsWith("radio ")) {   // wake radio <url>|none
            String u = arg.substring(6);
            u.trim();
            if (u == "none") settings::setWakeRadio(String());
            else if (u.startsWith("http://") || u.startsWith("https://")) settings::setWakeRadio(u);
            else Serial.println("[cmd] wake radio takes an http:// or https:// address, or none");
        } else if (arg == "on" || arg == "off") {
            settings::setWake(arg == "on", settings::wakeMinute(), settings::wakeDays());
        } else if (colon > 0 && isNumber(when.substring(0, colon)) && isNumber(when.substring(colon + 1)) &&
                   when.substring(0, colon).toInt() < 24 && when.substring(colon + 1).toInt() < 60) {
            settings::setWake(true, (uint16_t)(when.substring(0, colon).toInt() * 60 + when.substring(colon + 1).toInt()), days);
            net::Snapshot now = net::snapshot();
            if (!settings::wakeZoneId().length() && now.zoneId.length()) settings::setWakeZone(now.zoneId, now.zoneName);
        } else {
            Serial.println("[cmd] wake takes HH:MM [once|daily|weekdays|weekends], on, off or now");
        }
        if (arg != "now" && arg != "stop")
            Serial.printf("[cmd] wake-up %s %u:%02u, %s, zone \"%s\"%s\n", settings::wakeOn() ? "on" : "off",
                          (unsigned)(settings::wakeMinute() / 60), (unsigned)(settings::wakeMinute() % 60),
                          net::wake::daysText(settings::wakeDays()),
                          settings::wakeZoneName().length() ? settings::wakeZoneName().c_str() : "followed",
                          settings::wakeSkip() ? ", next one skipped" : "");
        if (arg != "now" && arg != "stop")
            Serial.printf("[cmd] wake-up music: %s\n", settings::wakeMusic().length() ? settings::wakeMusic().c_str() : "what the zone had");
        if (arg != "now" && arg != "stop")
            Serial.printf("[cmd] wake-up radio (on a HEOS player, and the backup of a silent zone): %s\n",
                          settings::wakeRadio().length() ? settings::wakeRadio().c_str() : "none");
    } else if (cmd == "night") {   // night <hour 0-23>|off: dimmer and warmer from then until 7:00
        if (arg == "off") settings::setNightFrom(-1);
        else if (isNumber(arg) && arg.toInt() >= 0 && arg.toInt() <= 23) settings::setNightFrom((int8_t)arg.toInt());
        else Serial.println("[cmd] night takes an hour 0-23, or off");
        Serial.printf("[cmd] night screen %s\n", settings::nightFrom() < 0 ? "off" : (String("from ") + settings::nightFrom() + ":00 to 7:00").c_str());
    } else if (cmd == "timer" && arg == "again") {   // what a hold on the header's ring does
        if (!settings::timerLast()) Serial.println("[cmd] no timer started from the screen yet");
        else {
            net::sleepTimer(settings::timerLast(), settings::timerSong());
            Serial.printf("[cmd] timer %u min again requested\n", (unsigned)settings::timerLast());
        }
    } else if (cmd == "timer" && arg.length()) {   // timer <min> [now|song] | off
        String minutes = arg;
        bool song = settings::timerSong();
        if (arg.endsWith(" now")) { song = false; minutes = arg.substring(0, arg.length() - 4); }
        else if (arg.endsWith(" song")) { song = true; minutes = arg.substring(0, arg.length() - 5); }
        minutes.trim();
        if (arg == "off") {
            net::sleepTimer(0, false);
            Serial.println("[cmd] timer off requested");
        } else if (arg.startsWith("+") && isNumber(arg.substring(1)) && arg.substring(1).toInt() >= 1) {
            net::sleepExtend((uint32_t)arg.substring(1).toInt());
            Serial.println("[cmd] timer extension requested");
        } else if (!isNumber(minutes) || minutes.toInt() < 1 || minutes.toInt() > 24 * 60) {
            Serial.println("[cmd] timer takes 1-1440 minutes, optionally followed by now or song, or off");
        } else {
            net::sleepTimer((uint32_t)minutes.toInt(), song);
            Serial.println("[cmd] timer requested");
        }
    } else if (cmd == "ota" && (arg == "check" || arg == "install")) {
        if (arg == "check") ota::requestCheck();
        else ota::requestInstall();
        Serial.printf("[cmd] ota %s requested\n", arg.c_str());
    } else if (cmd == "settings") {
        if (arg == "close") settingsui::close();
        else if (arg == "qr") {
            settingsui::open();
            settingsui::refresh(net::snapshot(), ota::status());
            settingsui::showPageQr();   // what the "QR code" button does, for a test over USB
        } else {
            settingsui::open();
            settingsui::refresh(net::snapshot(), ota::status());
        }
    } else if (cmd == "lang" && arg.length()) {
        i18n::Lang l;
        if (i18n::LANG_COUNT < 2) Serial.println("[cmd] this board's firmware is English only");
        else if (!i18n::parse(arg.c_str(), l)) Serial.println("[cmd] lang en|fr");
        else if (l == i18n::lang()) Serial.printf("[cmd] already %s\n", i18n::code(l));
        else {
            settings::setLang((uint8_t)l);
            Serial.printf("[cmd] language %s, restarting\n", i18n::code(l));
            delay(100);
            board::restart();
        }
    } else if (cmd == "tz" && arg.length()) {
        settings::setTz(arg == "default" ? "" : arg);
        settingsui::applyTz();
        Serial.printf("[cmd] time zone %s\n", settings::tz().c_str());
    } else if (cmd == "view" && arg.length()) {
        ui::setView(arg);
        Serial.printf("[cmd] view %s\n", ui::viewName());
    } else if (cmd == "colours") {
        settingsui::showColourTest();
    } else if (cmd == "warmth" && arg.length()) {
        settings::setWarmth((uint8_t)constrain(arg.toInt(), 0, 100));
        board::setWarmth(settings::warmth());
        Serial.printf("[cmd] colour warmth %d %%\n", (int)settings::warmth());
    } else if (cmd == "backlight" && arg.length()) {
        // Raw PWM level for hardware checks; the sleep logic takes over again on its next change.
        board::setBacklight((uint8_t)constrain(arg.toInt(), 0, 100));
        Serial.printf("[cmd] backlight %d %%\n", (int)constrain(arg.toInt(), 0, 100));
    } else if (cmd == "demo") {
        // demo [off|pos <ms>|manual on|off|slide <%>] | show <screen>|none | shots on|off | demo pos <ms> | demo manual on|off | demo slide <0-100>
        int sp2 = arg.indexOf(' ');
        String sub = sp2 < 0 ? arg : arg.substring(0, sp2), val = sp2 < 0 ? "" : arg.substring(sp2 + 1);
        if (sub == "pos") ui::demoSeek(val.toInt());
        else if (sub == "manual") ui::demoManualSlide(val != "off");
        else if (sub == "slide") ui::demoSlide(val.toInt());
        else ui::setDemo(sub != "off");
        Serial.printf("[cmd] demo %s %s\n", sub.c_str(), val.c_str());
    } else if (cmd == "show" && arg.length()) {
        Serial.printf("[cmd] show %s: %s\n", arg.c_str(), ui::showcase(arg) ? "ok" : "unknown, or not in demo");
    } else if (cmd == "shots" && arg.length()) {
        webupdate::enableScreenshots(arg != "off");
        Serial.printf("[cmd] screenshots over Wi-Fi %s (GET /screenshot)\n", arg != "off" ? "on until restart" : "off");
    } else if (cmd == "screenshot") {
        // ESP-IDF logs bypass Serial's lock and could land inside a data line: hold the
        // net task (the only other logger) during the dump. An in-flight request finishes first.
        net::pause(true);
        delay(300);
        screenshot();
        net::pause(false);
    } else if (cmd == "erase-all") {
        settings::eraseAll();
        Serial.println("[cmd] settings erased, restarting");
        delay(200);
        board::restart();
    } else if (cmd == "bringup") {
        g_bringup = true;
        bringup::show();
    } else if (cmd == "lib" && board::HAS_LIBRARY) {
        // lib search <text> | browse | find artist|album [name] | ui [close] | open <n> | back | more | actions <n> | action <n> | close-actions | show
        int sp = arg.indexOf(' ');
        String sub = sp < 0 ? arg : arg.substring(0, sp), rest = sp < 0 ? String() : arg.substring(sp + 1);
        if (sub == "search") net::library(net::LibOp::Search, -1, rest);
        else if (sub == "browse") net::library(net::LibOp::Browse);
        else if (sub == "ui") ui::openLibrary(rest != "close");
        else if (sub == "find") {
            int sp2 = rest.indexOf(' ');
            ui::findPlaying(rest.startsWith("album"), sp2 < 0 ? String() : rest.substring(sp2 + 1));
        }
        else if (sub == "open") net::library(net::LibOp::Drill, rest.toInt());
        else if (sub == "back") net::library(net::LibOp::Back);
        else if (sub == "more") net::library(net::LibOp::More);
        else if (sub == "actions") net::library(net::LibOp::Actions, rest.toInt());
        else if (sub == "action") net::library(net::LibOp::Action, rest.toInt());
        else if (sub == "close-actions") net::library(net::LibOp::CloseActions);
        else if (sub == "show") {
            auto page = net::snapshot().library;
            if (!page) Serial.println("[lib] nothing open");
            else {
                String path;
                for (const String &p : page->path) path += (path.length() ? " > " : "") + p;
                Serial.printf("[lib] %s (%u of %d)%s%s\n", path.c_str(), (unsigned)page->items.size(), page->total,
                              page->message.length() ? "  message: " : "", page->message.c_str());
                for (size_t i = 0; i < page->items.size() && i < 60; i++) {
                    const net::LibItem &it = page->items[i];
                    Serial.printf("[lib] %2u %-12s %s%s%s%s\n", (unsigned)i, it.hint.c_str(), it.title.c_str(),
                                  it.subtitle.length() ? "  -  " : "", it.subtitle.c_str(), it.thumb ? "  [img]" : "");
                }
                if (page->actionsFor.length()) {
                    Serial.printf("[lib] actions for \"%s\":\n", page->actionsFor.c_str());
                    for (size_t i = 0; i < page->actions.size(); i++)
                        Serial.printf("[lib]   %u %s\n", (unsigned)i, page->actions[i].title.c_str());
                }
            }
        } else Serial.println("[cmd] lib search <text> | browse | find artist|album [name] | ui [close] | open <n> | back | more | actions <n> | action <n> | show");
    } else if (cmd == "restart") board::restart();
    else help();
}

void pollSerial() {
    while (Serial.available()) {
        char c = Serial.read();
        if (c == '\n' || c == '\r') {
            if (g_line.length()) handleCommand(g_line);
            g_line = "";
        } else if (g_line.length() < 200) {
            g_line += c;
        }
    }
}

}  // namespace

void setup() {
    Serial.begin(115200);
    delay(300);
    Serial.printf("\n[tft-panel] boot, firmware %s, board %s\n", FW_VERSION, board::BOARD_NAME);

    board::cleanResetIfNeeded();   // before touching the display: see board.h
    g_ok = board::begin();
    const board::Info &info = board::info();
    Serial.printf("[tft-panel] psram=%u flash=%u i2c=[%s] pca9557=%d touch=%d addr=0x%02X id=%s fw=0x%04X res=%ux%u\n",
                  (unsigned)info.psramBytes, (unsigned)info.flashBytes, info.i2cDevices.c_str(),
                  info.pca9557, info.touch, info.touchAddr, info.touchId, info.touchFw,
                  info.touchXRes, info.touchYRes);
    if (info.error.length()) Serial.printf("[tft-panel] ERROR: %s\n", info.error.c_str());
    // Before anything is blamed on the panel: is this image even on the right board?
    String verdict = board::hardwareVerdict();
    if (verdict.length()) Serial.printf("[tft-panel] WRONG BOARD: %s\n", verdict.c_str());
    if (!g_ok) {
        Serial.println("[tft-panel] FATAL: display not initialised, halting");
        return;
    }

    if (!fonts::begin()) Serial.println("[tft-panel] ERROR: TTF fonts unavailable, accents will be missing");
    settings::begin();
    // Before anything draws or serves a page: no screen is rebuilt when it changes (a restart).
    if (i18n::LANG_COUNT > 1) i18n::setLang((i18n::Lang)settings::lang());
    net::begin();
    board::setWarmth(settings::warmth());   // white balance before the first frame
    ui::show();
    lv_refr_now(board::display());   // first frame into the framebuffer…
    board::setBacklight(settings::brightness());   // …then light it (Elecrow: backlight last); ui owns it from here
    Serial.println("[tft-panel] ui shown; type 'help' on this console for commands");
}

void loop() {
    if (!g_ok) {
        delay(1000);
        return;
    }
    pollSerial();
    if (g_bringup) bringup::tick();
    else ui::tick();
    lv_timer_handler();
    delay(5);
}
