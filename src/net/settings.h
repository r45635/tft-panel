// Persistent panel settings, stored in NVS only (never in the repo or the firmware image).
#pragma once

#include <Arduino.h>

#include "../board/board_pins.h"
#include "source_choice.h"   // SourceKind

namespace settings {

struct Settings {
    String wifiSsid;
    String wifiPass;
    String companionUrl;   // "http://host:port"; empty = discover via mDNS
    String accessToken;    // companion ACCESS_TOKEN; empty = none
    String zoneId;         // pinned zone; empty = follow the playing zone
    SourceKind source = SourceKind::Auto;
    String serverHost;     // direct mode: "host:port" to skip discovery; empty = find it
    String serverId;       // direct mode: the server this pairing belongs to
    String serverToken;    // direct mode: the pairing token, so it is asked for only once
    // Where lyrics come from when the music source has none (src/net/lyrics_ladder.h): a
    // companion found on the network always comes first; this is the fallback - "" = none typed,
    // "none" = do without lyrics, anything else = an LRCLIB-compatible server's base URL.
    String lyricsUrl;
    String lyricsToken;    // bearer token, for a lyrics server that asks for one
    String webToken;       // what a browser shows instead of typing the code again
    String weatherPlace;   // town shown on the idle clock; empty = no weather
    String newsUrl;        // RSS or Atom feed slid under the clock; empty = no headlines
    String apPass;         // setup AP password, generated once per device
    int32_t leadMs = 250;  // show each lyric line this much before its timestamp
    bool backdrop = true;  // cover art as the screen background
    bool scroll = true;    // animate lyric lines sliding up
    bool hifiInputs = false;  // a HEOS player's own inputs (the TV) count as music for `auto`
    int32_t sleepMin = 10; // nothing playing this long → backlight off (0 = never; dims after 1 min)
    uint8_t view = 0;      // last view chosen by a swipe: 0 = lyrics, 1 = cover
    uint8_t brightness = 100;  // backlight when awake, 10..100 %
    bool clock = true;     // big clock on the dimmed screen when nothing plays
    bool timerSong = true; // sleep timer: let the song playing when the time is up finish first
    bool timerDark = true;  // sleep timer: the screen goes black 10 s after a touch while it runs
    bool timerHifiOff = false;  // sleep timer: the hi-fi linked to the zone is switched off at the end
    // Which hi-fi switches on and off with which output (src/net/hifi.h, "id\tname\tdevice\n").
    String hifiLinks;
    uint16_t timerLastMin = 0; // sleep timer: the last duration started (0 = none yet)
    int8_t nightFrom = -1;     // night screen: dimmer and warmer from this hour until 7:00 (-1 = off)
    bool wakeOn = false;       // wake-up: play the zone at wakeMinute on wakeDays
    uint16_t wakeMinute = 7 * 60;   // minutes after midnight
    uint8_t wakeDays = 0x3E;
    String wakeZoneId, wakeZoneName;   // the zone the wake-up plays (empty = the followed one)
    bool wakeSkip = false;     // the next ring is skipped (then it rings again as usual)
    String wakeMusic;          // a playlist, album, artist or track to wake to; empty = what the zone had
    String wakeRadio;          // an internet radio (URL) played on a HEOS player: the wake-up's music on a
                               // player, and its backup when the music server's zone stays silent
    uint8_t warmth = board::DEFAULT_WARMTH;   // colour warmth 0..100 %, against a bluish panel white
    String tz;             // POSIX TZ string; empty = DEFAULT_TZ
    uint8_t lang = 0;      // i18n::Lang: 0 = English, 1 = French (read once at boot)
};

// US Eastern by default; changed on the settings screen (console: tz <POSIX TZ>).
constexpr const char *DEFAULT_TZ = "EST5EDT,M3.2.0,M11.1.0";

void begin();                 // loads from NVS
Settings get();               // copy taken under the lock (safe from any task)

void setWifi(const String &ssid, const String &pass);
void setCompanion(const String &url);
void setToken(const String &token);
void setZone(const String &zoneId);
void setSource(SourceKind kind);
SourceKind source();
void setServerHost(const String &hostPort);
void setLyricsUrl(const String &url);
void setLyricsToken(const String &token);
void setWeatherPlace(const String &place);
String webToken();            // created on the first correct code, kept until forgotten
void forgetWebTokens();
void setNewsUrl(const String &url);
// Direct mode's pairing, kept per server so a different one asks again.
void setPairing(const String &serverId, const String &token);
void forgetPairing();
void setLead(int32_t ms);
int32_t leadMs();              // cheap, lock-free (read every frame by the UI)
void setBackdrop(bool on);
bool backdrop();
void setScroll(bool on);
bool scroll();
void setHifiInputs(bool on);
bool hifiInputs();
void setSleepMin(int32_t minutes);
int32_t sleepMin();
void setView(uint8_t view);
uint8_t view();
void setBrightness(uint8_t percent);
uint8_t brightness();
void setClock(bool on);
bool clock();
void setTimerSong(bool on);   // the sleep timer's "finish the song" preference
bool timerSong();
void setTimerDark(bool on);   // the sleep timer's "no light" preference
bool timerDark();
void setTimerHifiOff(bool on);   // the sleep timer's "turn the hi-fi off" preference
bool timerHifiOff();
void setHifiLinks(const String &text);   // src/net/hifi.h formatLinks()
String hifiLinks();
void setTimerLast(uint16_t minutes);   // the last duration started, for "again"
uint16_t timerLast();
// The volumes a sleep timer's fade is to put back ("id\tvalue\n" per output), kept in flash from
// the first fade step until they are verified back, so a restart mid-fade still restores them.
void setSleepLevels(const String &blob);
void setNightFrom(int8_t hour);   // the night screen's first hour, -1 = off
int8_t nightFrom();
void setWake(bool on, uint16_t minute, uint8_t days);   // the wake-up alarm
bool wakeOn();
uint16_t wakeMinute();
uint8_t wakeDays();
void setWakeZone(const String &id, const String &name);
String wakeZoneId();
String wakeZoneName();
void setWakeMusic(const String &name);
String wakeMusic();
void setWakeRadio(const String &url);
String wakeRadio();
void setWakeSkip(bool skip);
bool wakeSkip();
// The level the wake-up's rise climbs to, per output (src/net/wake_alarm.h formatLevels()).
void setWakeLevels(const String &blob);
String wakeLevels();
String sleepLevels();
void setWarmth(uint8_t percent);
uint8_t warmth();
void setLang(uint8_t lang);   // takes effect at the next boot
uint8_t lang();
void setTz(const String &tz);
String tz();                   // never empty: DEFAULT_TZ when unset
void forgetWifi();
void eraseAll();

}  // namespace settings
