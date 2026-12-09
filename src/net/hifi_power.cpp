#include "hifi_power.h"

#include <HTTPClient.h>
#include <WiFi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <mdns.h>

#include <vector>

#include "hifi.h"
#include "net.h"
#include "net_internal.h"
#include "settings.h"

namespace net::hifi {
namespace {

struct Player {
    String name, ip;
    int8_t power = -1;
};

struct Request {
    enum Kind : uint8_t { Power, Watch, Scan } kind;
    bool on;
    char device[96];
};

// Created before app_main (static init): the UI may queue a request before the net task runs.
QueueHandle_t g_requests = xQueueCreate(8, sizeof(Request));
std::vector<Player> g_players;
uint32_t g_scannedAt = 0, g_polledAt = 0, g_watchUntil = 0;
bool g_scanned = false, g_watching = false, g_scanWanted = false;

// Steps waiting for their time: the amplifier after the player, a sleep timer's switch-off.
struct Step {
    uint32_t at;
    String device, zoneId;
    bool on;   // true: the amplifier on (the player already is); false: both off
};
std::vector<Step> g_steps;

void publish() {
    std::vector<HifiDevice> list;
    for (const Player &p : g_players) list.push_back({p.name, p.power});
    internal::publishHifi(std::move(list));
}

// The HEOS players announced on the network (_heos-audio._tcp): name and IPv4.
void scan() {
    g_scannedAt = millis();
    g_scanned = true;
    if (WiFi.status() != WL_CONNECTED) return;
    internal::ensureMdns();
    mdns_result_t *results = nullptr;
    if (mdns_query_ptr("_heos-audio", "_tcp", 2000, 16, &results) != ESP_OK) return;
    std::vector<Player> found;
    for (mdns_result_t *r = results; r; r = r->next) {
        if (!r->instance_name) continue;
        for (mdns_ip_addr_t *a = r->addr; a; a = a->next) {
            if (a->addr.type != MDNS_IP_PROTOCOL_V4 || !a->addr.u_addr.ip4.addr) continue;
            Player p{r->instance_name, IPAddress(a->addr.u_addr.ip4.addr).toString(), -1};
            for (const Player &old : g_players)
                if (old.name == p.name) p.power = old.power;
            bool dup = false;
            for (const Player &f : found) dup = dup || f.name == p.name;
            if (!dup) found.push_back(p);
            break;
        }
    }
    if (results) mdns_query_results_free(results);
    Serial.printf("[hifi] %u player(s) on the network\n", (unsigned)found.size());
    g_players = std::move(found);
    publish();
}

Player *find(const String &device, bool rescan) {
    for (Player &p : g_players)
        if (p.name == device) return &p;
    if (!rescan) return nullptr;
    scan();
    for (Player &p : g_players)
        if (p.name == device) return &p;
    return nullptr;
}

// One SOAP call to the player's ACT service. The answer body, empty on failure.
String call(const Player &p, const char *action, const String &args, int *codeOut = nullptr) {
    WiFiClient client;
    HTTPClient http;
    http.setConnectTimeout(1500);
    http.setTimeout(3000);
    String body;
    int code = -1;
    if (http.begin(client, "http://" + p.ip + ":" + String(PORT) + CONTROL_PATH)) {
        http.addHeader("Content-Type", "text/xml; charset=\"utf-8\"");
        http.addHeader("SOAPACTION", String("\"") + SERVICE + "#" + action + "\"");
        code = http.POST(envelope(action, args));
        if (code == 200) body = http.getString();
        http.end();
    }
    if (codeOut) *codeOut = code;
    if (code != 200) Serial.printf("[hifi] %s: %s failed (%d)\n", p.name.c_str(), action, code);
    return body;
}

int8_t queryPower(Player &p) {
    String a = call(p, "GetDevicePowerState", "");
    int8_t v = a.length() ? parsePower(a) : -1;
    if (v != p.power) {
        p.power = v;
        publish();
    }
    return v;
}

bool playerTo(Player &p, bool on) {
    int code = 0;
    call(p, "SetDevicePowerState", playerArgs(on), &code);
    if (code != 200) return false;
    p.power = on ? 1 : 0;
    publish();
    return true;
}

void ampTo(Player &p, bool on) {
    Profile prof = parseProfile(call(p, "GetExternalDeviceProfile", ""));
    if (!prof.drivesAmp()) {
        Serial.printf("[hifi] %s drives no amplifier (%s)\n", p.name.c_str(), prof.control.c_str());
        return;
    }
    call(p, "SetExternalPowerState", ampArgs(prof, on));
    Serial.printf("[hifi] %s: amplifier %s (%s, %s)\n", p.name.c_str(), on ? "on" : "off", prof.type.c_str(),
                  prof.control.c_str());
}

void offNow(const String &device) {
    Player *p = find(device, true);
    if (!p) {
        Serial.printf("[hifi] \"%s\" not on the network\n", device.c_str());
        return;
    }
    ampTo(*p, false);   // the amplifier first: the player relays the order
    if (playerTo(*p, false)) Serial.printf("[hifi] %s: off\n", device.c_str());
}

void runRequest(const Request &r) {
    switch (r.kind) {
        case Request::Power:
            if (r.on) switchOn(r.device);
            else offNow(r.device);
            g_polledAt = 0;   // the zone list shows the result soon
            break;
        case Request::Watch:
            g_watching = r.on;
            if (r.on) g_polledAt = 0;
            if (r.on && !g_scanned) g_scanWanted = true;
            break;
        case Request::Scan:
            g_scanWanted = true;
            break;
    }
}

}  // namespace

int8_t powerState(const String &device) {
    Player *p = find(device, true);
    return p ? queryPower(*p) : -1;
}

bool switchOn(const String &device) {
    Player *p = find(device, true);
    if (!p) {
        Serial.printf("[hifi] \"%s\" not on the network\n", device.c_str());
        return false;
    }
    if (!playerTo(*p, true)) return false;
    Serial.printf("[hifi] %s: on, the amplifier in %u s\n", device.c_str(), (unsigned)(AMP_AFTER_PLAYER_MS / 1000));
    g_steps.push_back({millis() + AMP_AFTER_PLAYER_MS, device, String(), true});
    return true;
}

void switchOffAt(const String &device, uint32_t atMs, const String &zoneId) {
    g_steps.push_back({atMs, device, zoneId, false});
}

void tick(uint32_t now) {
    Request r;
    while (xQueueReceive(g_requests, &r, 0) == pdTRUE) runRequest(r);
    if (WiFi.status() != WL_CONNECTED) return;
    // Who is on the network: once Wi-Fi is up (a zone may match a player by name), when asked,
    // and every 10 minutes after that (a player's address can change).
    if (g_scanWanted || !g_scanned || now - g_scannedAt > 10 * 60 * 1000UL) {
        g_scanWanted = false;
        scan();
    }
    for (size_t i = 0; i < g_steps.size();) {
        if ((int32_t)(now - g_steps[i].at) < 0) {
            i++;
            continue;
        }
        Step s = g_steps[i];
        g_steps.erase(g_steps.begin() + i);
        if (s.on) {
            if (Player *p = find(s.device, false)) ampTo(*p, true);
        } else {
            Snapshot snap = snapshot();
            if (s.zoneId.length() && snap.zoneId == s.zoneId && snap.playing())
                Serial.printf("[hifi] %s stays on: the zone plays again\n", s.device.c_str());
            else
                offNow(s.device);
        }
    }
    // The zone list is open: its power buttons show what is true now.
    if (g_watching && now - g_polledAt > 4000) {
        g_polledAt = now;
        // The players some zone switches (linked or matched by name), not every one on the
        // network: one that does not answer costs its connect timeout each round.
        Snapshot snap = snapshot();
        std::vector<Link> links = parseLinks(settings::hifiLinks());
        std::vector<String> used;
        if (snap.zones)
            for (const ZoneInfo &z : *snap.zones) used.push_back(deviceForZone(links, z.outputIds, z.name, snap.hifi));
        for (Player &p : g_players)
            for (const String &u : used)
                if (u == p.name) {
                    queryPower(p);
                    break;
                }
    }
}

}  // namespace net::hifi

namespace net {

namespace {
void queueHifi(uint8_t kind, bool on, const String &device) {
    hifi::Request r{};
    r.kind = (hifi::Request::Kind)kind;
    r.on = on;
    strlcpy(r.device, device.c_str(), sizeof r.device);
    if (xQueueSend(hifi::g_requests, &r, 0) != pdTRUE) Serial.println("[hifi] busy: request dropped");
}
}  // namespace

void hifiPower(const String &device, bool on) { queueHifi(hifi::Request::Power, on, device); }
void hifiWatch(bool on) { queueHifi(hifi::Request::Watch, on, String()); }
void hifiScan() { queueHifi(hifi::Request::Scan, false, String()); }

}  // namespace net
