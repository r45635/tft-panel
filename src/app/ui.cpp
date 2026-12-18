#include "ui.h"
#include "seek_map.h"

#include <Arduino.h>
#include <esp_timer.h>
#include <lvgl.h>

#include "src/misc/cache/instance/lv_image_cache.h"   // lv_image_cache_drop (not in lvgl.h)

#include "../net/net.h"
#include "../net/ota.h"
#include "../net/web_update.h"
#include "../net/settings.h"
#include "../net/wake_alarm.h"
#include "../net/zone_group.h"
#include "../board/board.h"
#include "../board/board_pins.h"
#include "../layout.h"
#include "fonts.h"
#include "i18n.h"
#include "keyboard.h"
#include "settings_screen.h"
#include "library_screen.h"
#include "queue_screen.h"
#include "wifi_screen.h"
#include "showcase.h"
#include "../net/hifi.h"
#include "view_choice.h"
#include "volume_view.h"
#include "../version.h"

#include <vector>

extern "C" const lv_image_dsc_t tft_icon;   // tft_icon.c (tools/tft_icon.py)

namespace ui {
namespace {

using layout::S;
using layout::SCREEN_H;
using layout::SCREEN_W;
using layout::X;
using layout::Y;

constexpr uint32_t COL_BG = 0x0B0B0C;
constexpr uint32_t COL_TEXT = 0xF2F2F2;
constexpr uint32_t COL_DIM = 0x78787C;
constexpr uint32_t COL_MID = 0xAEAEB2;
constexpr uint32_t COL_ACCENT = 0x6DB56D;
constexpr uint32_t COL_PRIMARY = 0x3B7A3B;   // main button of a dialog: the accent, dark enough for white text
constexpr uint32_t COL_ERROR = 0xFFB0A0;

constexpr int LYRIC_ROWS = 5;   // 2 before, current, 2 after
constexpr int CURRENT_ROW = 2;

lv_obj_t *g_scr = nullptr;
lv_obj_t *g_bg = nullptr;                      // cover backdrop, behind everything
lv_obj_t *g_thumb = nullptr;                   // cover thumbnail left of the title
std::shared_ptr<const Picture> g_shownBackdrop, g_shownThumb;
uint32_t g_seenCoverSerial = UINT32_MAX;
const int TRACK_X = X(24), TRACK_W = SCREEN_W - 2 * X(24);   // title/artist box without a thumbnail
const int THUMB_GAP = X(14);

// Header
lv_obj_t *g_zone = nullptr, *g_status = nullptr;
lv_obj_t *g_boxBadge = nullptr;   // the zone's hi-fi plays something the source chosen by hand does not show
// The sleep timer: a small ring in the header (the minutes left inside, the arc emptying), shown
// while it runs and, faint, while the controls are up; a tap opens its page.
lv_obj_t *g_sleepBtn = nullptr, *g_sleepArc = nullptr, *g_sleepBtnLabel = nullptr;
lv_obj_t *g_wakeBadge = nullptr;   // header: a bell and the time while a wake-up is set
lv_obj_t *g_slpPopup = nullptr, *g_slpArc = nullptr, *g_slpBig = nullptr, *g_slpUnit = nullptr, *g_slpState = nullptr;
lv_obj_t *g_slpChips[5] = {}, *g_slpWakeLabel = nullptr;
// The wake-up's page: on/off, the hour and minutes, the days.
lv_obj_t *g_wakePopup = nullptr, *g_wakeOn = nullptr, *g_wakeHour = nullptr, *g_wakeMin = nullptr, *g_wakeDayBtn[4] = {}, *g_wakeNext = nullptr;
lv_obj_t *g_wakeZone = nullptr, *g_wakeSkipLabel = nullptr, *g_wakeMusicLabel = nullptr;
lv_obj_t *g_wakeVolLabel = nullptr;   // the wake level the rise climbs to; a tap forgets it
lv_obj_t *g_musicEdit = nullptr, *g_musicTa = nullptr;   // typing the wake-up's music
std::vector<String> g_wakeZoneIds;   // the dropdown's zones, in its order
// While the wake-up rings: "Good morning", Stop / Let it play.
lv_obj_t *g_ringPopup = nullptr;
bool g_sawRinging = false;
constexpr uint8_t WAKE_DAYS[] = {net::wake::ONCE, net::wake::EVERY_DAY, net::wake::WEEKDAYS, net::wake::WEEKENDS};
lv_obj_t *g_slpSong = nullptr, *g_slpDark = nullptr, *g_slpMore = nullptr, *g_slpStop = nullptr;
// "Turn the hi-fi off": only when the followed zone switches a hi-fi (src/net/hifi.h); the page
// grows by one row for it, so without one it is the page it was.
lv_obj_t *g_slpBox = nullptr, *g_slpHifi = nullptr, *g_slpHifiText = nullptr;
constexpr int SLEEP_PAGE_H = 340, SLEEP_HIFI_ROW_H = 46;
constexpr uint32_t SLEEP_EXTEND_MIN = 15;
constexpr uint32_t SLEEP_DARK_MS = 10000;   // "no light": black this long after the last touch
constexpr int SLEEP_CHOICES_MIN[] = {15, 30, 45, 60, 90};
// The page's ring is a dial: once round is two hours, a finger sets it in 5-minute steps.
constexpr int32_t SLEEP_DIAL_MAX_MIN = 120, SLEEP_DIAL_STEP_MIN = 5;
bool g_slpDialing = false, g_slpDialMoved = false;
int32_t dialMinutes(int32_t v) { return (v + SLEEP_DIAL_STEP_MIN / 2) / SLEEP_DIAL_STEP_MIN * SLEEP_DIAL_STEP_MIN; }
// Set when the sleep timer pauses the zone: the screen goes off with the music, until a touch.
uint32_t g_sleepOffAt = 0, g_touchAt = 0;
uint32_t g_darkAt = 0;   // "no light" made the screen black: it stays so until a touch
bool g_sawSleepPausing = false;
// "Playing" in the brand's own hand: the five bars of the TextFromTrack mark (assets/brand/
// icon.svg), dancing. A word in 16 px in a corner is not read from a sofa - two panels side by
// side, both playing, looked equally idle. Inside the 24 px header mark each bar would be under
// a pixel wide, so they live where the word was, at a size the eye catches.
constexpr int EQ_BARS = 5;
const int EQ_REST[EQ_BARS] = {6, 14, 22, 10, 3};      // the mark's own heights, on its 96 grid
const uint32_t EQ_MS[EQ_BARS] = {520, 770, 430, 650, 590};   // never a common multiple: no pulse
lv_obj_t *g_eq = nullptr, *g_eqBar[EQ_BARS] = {};
bool g_eqRunning = false;
// Track
lv_obj_t *g_title = nullptr, *g_artist = nullptr;
// Lyrics stage
lv_obj_t *g_stage = nullptr;     // fixed box, clips the sliding rows
lv_obj_t *g_rowsBox = nullptr;   // flex column of rows, translated while sliding
lv_obj_t *g_rows[LYRIC_ROWS] = {};
lv_obj_t *g_message = nullptr;   // centred message when there is nothing to sing
// Progress
lv_obj_t *g_bar = nullptr, *g_elapsed = nullptr, *g_total = nullptr;
// Two views, switched by a horizontal swipe (instantly: a full-screen frame costs ~130 ms,
// an animated wipe would only get 3-4 frames). Lyrics view = everything above in a
// transparent container; cover view = big cover, large title/artist, current lyric line.
using View = viewchoice::View;   // Lyrics, Cover, Clock (src/app/view_choice.h)
constexpr int VIEW_COUNT = 3;   // swipes wrap around: left = next, right = previous
lv_obj_t *g_lyricsView = nullptr, *g_coverView = nullptr;
lv_obj_t *g_bigCover = nullptr, *g_cvTitle = nullptr, *g_cvArtist = nullptr, *g_cvAlbum = nullptr;
lv_obj_t *g_cvLyric = nullptr, *g_cvBar = nullptr, *g_cvElapsed = nullptr, *g_cvTotal = nullptr;
lv_obj_t *g_pageDots[VIEW_COUNT] = {};
std::shared_ptr<const Picture> g_shownBig;
View g_view = View::Lyrics;
// A swipe on a track without lyrics only holds for that track while it has none: it is never
// saved, so the panel never stays stuck on covers once lyrics show up.
String g_overrideTrack;
View g_overrideView = View::Lyrics;
// Setup overlay
lv_obj_t *g_setup = nullptr, *g_qrWifi = nullptr, *g_qrUrl = nullptr, *g_setupText = nullptr;
// Controls bar (shown on a tap, hides itself) and zone picker
constexpr uint32_t CONTROLS_HIDE_MS = 6000;
constexpr uint32_t COMMAND_ERROR_MS = 5000;
// The pairing hint (net.h) shows this long, once per start, then lives on in Settings only.
constexpr uint32_t PAIRING_HINT_MS = 20000;
lv_obj_t *g_controls = nullptr, *g_btnZone = nullptr, *g_zoneBtnLabel = nullptr, *g_btnQueue = nullptr;
lv_obj_t *g_btnPrev = nullptr, *g_btnPlay = nullptr, *g_btnNext = nullptr, *g_playIcon = nullptr;
lv_obj_t *g_btnVolDown = nullptr, *g_btnVolUp = nullptr, *g_volLabel = nullptr;
lv_obj_t *g_picker = nullptr, *g_pickerList = nullptr;
std::vector<String> g_pickerIds;
std::vector<String> g_pickerOtherIds;   // the zones of the side not in use (Snapshot::otherZones)
// The sheet behind a zone row's "•••": what can be done with that zone, asked before it is done.
lv_obj_t *g_zoneSheet = nullptr, *g_zoneSheetTitle = nullptr, *g_zoneSheetLine = nullptr;
lv_obj_t *g_zoneMove = nullptr, *g_zoneJoin = nullptr, *g_zoneSplit = nullptr;
lv_obj_t *g_zoneConfirm = nullptr;   // the question's "yes" (its label says which)
String g_actZone, g_actHost;   // the zone the sheet is about, and the followed zone it showed
int g_actWhat = -1;            // the action asked about (0 move, 1 join, 2 ungroup); -1 = the menu
// The zone list's power buttons: the symbol to colour, the player it switches, its zone.
struct PickerPower {
    lv_obj_t *icon;
    String device, zoneId;
};
std::vector<PickerPower> g_pickerPower;

uint32_t g_controlsShownAt = 0;
bool g_errorShown = false;
bool g_hintStarted = false, g_hintShown = false;
uint32_t g_hintSince = 0;

// Smooth scroll: the stage slides up from where the next line was to its new place.
// A full-stage frame costs ~88 ms (render ~68 + flush ~20, PSRAM-bound): ~11 fps. A longer
// slide gives smaller steps rather than more frames per second.
constexpr uint32_t SCROLL_MS = 400;
uint32_t g_scrollFrames = 0, g_scrollStartedAt = 0;
int32_t g_scrollFrom = 0;

// Screen sleep: dims after a minute without playback, backlight off after settings::sleepMin().
// A touch wakes it; the touch that wakes a dark screen does nothing else.
enum class Screen : uint8_t { On, Dimmed, Off };
constexpr uint32_t DIM_AFTER_MS = 60 * 1000;
// A menu or popup left open closes by itself after this long without a touch, so the screen can
// dim, show the clock and go off as usual.
constexpr uint32_t MENU_IDLE_MS = 2 * 60 * 1000;
constexpr uint8_t BRIGHT_DIM = 12;   // awake level: settings::brightness()
// The night screen (settings::nightFrom() to 7:00): awake no brighter than this, and warmer.
constexpr uint8_t NIGHT_BRIGHT = 25, NIGHT_WARMTH = 80, NIGHT_UNTIL = 7;
bool g_night = false;
bool g_sunrise = false;   // the 10 min before the wake-up: the screen lights up from black

// Whether the night screen applies now: the hour is in [from, 7:00) and the clock is set.
bool nightNow() {
    int8_t from = settings::nightFrom();
    if (from < 0) return false;
    time_t t = time(nullptr);
    struct tm lt;
    localtime_r(&t, &lt);
    if (lt.tm_year + 1900 < 2025) return false;   // SNTP has not answered: no idea what time it is
    int h = lt.tm_hour;
    return from >= NIGHT_UNTIL ? (h >= from || h < NIGHT_UNTIL) : (h >= from && h < NIGHT_UNTIL);
}

uint8_t awakeBrightness() {
    uint8_t b = settings::brightness();
    return g_night && b > NIGHT_BRIGHT ? NIGHT_BRIGHT : b;
}
Screen g_screen = Screen::On;
uint32_t g_activeAt = 0;
int32_t g_backlight = 100;        // current level, animated
bool g_swallowTouch = false;      // the press that woke a dark screen, until its release
lv_indev_t *g_hookedIndev = nullptr;

// Firmware update: badge in the header when a release is available, confirmation dialog,
// full-screen progress while it installs.
lv_obj_t *g_otaBadge = nullptr, *g_otaBadgeLabel = nullptr;
lv_obj_t *g_otaConfirm = nullptr, *g_otaConfirmText = nullptr;
lv_obj_t *g_otaProgress = nullptr, *g_otaProgressText = nullptr, *g_otaBar = nullptr, *g_otaClose = nullptr;
uint32_t g_seenOtaVersion = UINT32_MAX;
ota::Status g_ota;

// Idle clock: over everything but the update screens, while the screen is dimmed and nothing
// plays (settings::clock()). Redrawn once a minute.
lv_obj_t *g_clock = nullptr, *g_clockTime = nullptr, *g_clockDate = nullptr, *g_clockTrack = nullptr;
lv_obj_t *g_clockWeather = nullptr, *g_clockNews = nullptr;
uint32_t g_clockWeatherSerial = 0, g_clockNewsSerial = 0;
bool g_newsDirty = false;      // the ticker must be rebuilt whatever the serial says
int g_clockMinute = -1;
bool g_clockForced = false;    // showcase: shown with a fixed time
bool g_demoManualSlide = false;   // showcase: the slide is stepped by the console, not animated
int32_t g_demoPos = 98000;

// Volume popup (tap the volume value): one row per output of the zone, each with its own slider
// (or - / + for an incremental output) and its own mute, as the music server's app does for a
// group. Offset popup (long press on the lyrics): -/+ 250 ms, applied at once on screen, saved to
// the companion after a short pause.
struct VolRow {
    String id;
    lv_obj_t *row = nullptr, *name = nullptr, *value = nullptr, *slider = nullptr, *mute = nullptr;
    uint32_t touchedAt = 0, sentAt = 0;
    bool dirty = false;
};
lv_obj_t *g_volPopup = nullptr, *g_volBox = nullptr, *g_volTitle = nullptr, *g_volList = nullptr, *g_volDone = nullptr;
std::vector<VolRow> g_volRows;   // rebuilt when the zone's outputs change
lv_obj_t *g_offPopup = nullptr, *g_offValue = nullptr;
int32_t g_offsetLocal = 0;
uint32_t g_offsetChangedAt = 0;
bool g_offsetPending = false;
String g_offsetTrack;

// Code for the local upload page (http://tft-panel-xxxx.local/update), shown while valid.
lv_obj_t *g_codePopup = nullptr, *g_codeValue = nullptr, *g_codeName = nullptr;
uint32_t g_shownCode = 0;

uint32_t g_seenVersion = UINT32_MAX;
net::Snapshot g_s;
uint32_t g_seenLyricsSerial = UINT32_MAX;
int g_shownIndex = INT32_MIN;
uint32_t g_lastProgress = 0;
String g_qrWifiData, g_qrUrlData;

void syncVolumePopup();
void syncSleepTimer();
void openSleepPage();
void openWakePage();

// Showcase (console "demo"): invented content through the normal UI path; nothing is ever sent
// to the companion while it is on (live() guards every command).
bool g_demo = false;
bool live() { return !g_demo; }

lv_obj_t *label(lv_obj_t *parent, const lv_font_t *font, uint32_t colour) {
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(colour), 0);
    lv_label_set_text(l, "");
    return l;
}

// Only touch LVGL when something changed: every set_text / style set invalidates the
// area, and each redraw is a CPU copy into the PSRAM framebuffer that competes with the
// RGB DMA refill (seen as flickering dots around labels refreshed 3x per second).
void setText(lv_obj_t *l, const char *t) {
    const char *cur = lv_label_get_text(l);
    if (!cur || strcmp(cur, t) != 0) lv_label_set_text(l, t);
}

// Too long for its box: the text slides to the end, pauses, slides back (LVGL's bounce scroll),
// instead of being cut with "...". Slow, so it reads and costs few redraws.
void marquee(lv_obj_t *l) {
    lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_SCROLL);
    lv_obj_set_style_anim_duration(l, lv_anim_speed_clamped(S(35), 600, 30000), 0);
}

// Multi-line boxes (cover view): wrapped on up to `maxLines` (set by boundedLabel) when it
// fits, else on one line that scrolls.
void setFitText(lv_obj_t *l, const char *t) {
    int maxLines = (int)(intptr_t)lv_obj_get_user_data(l);
    const lv_font_t *font = lv_obj_get_style_text_font(l, LV_PART_MAIN);
    lv_point_t size;
    // The style width (fixed), not the coordinates, which are 0 before the first layout.
    lv_text_get_size(&size, t, font, 0, 0, lv_obj_get_style_width(l, LV_PART_MAIN), LV_TEXT_FLAG_NONE);
    int lines = (size.y + lv_font_get_line_height(font) / 2) / lv_font_get_line_height(font);
    lv_label_long_mode_t mode = lines > maxLines ? LV_LABEL_LONG_MODE_SCROLL : LV_LABEL_LONG_MODE_WRAP;
    if (lv_label_get_long_mode(l) != mode) {
        if (mode == LV_LABEL_LONG_MODE_SCROLL) marquee(l);
        else lv_label_set_long_mode(l, mode);
    }
    setText(l, t);
}

void setTextColour(lv_obj_t *o, uint32_t colour) {
    lv_color_t c = lv_color_hex(colour);
    if (!lv_color_eq(lv_obj_get_style_text_color(o, LV_PART_MAIN), c)) lv_obj_set_style_text_color(o, c, 0);
}

void setHidden(lv_obj_t *o, bool hidden) {
    if (lv_obj_is_hidden(o) != hidden) lv_obj_set_hidden(o, hidden);
}

void fmtTime(char *buf, size_t n, uint32_t ms) {
    uint32_t s = ms / 1000;
    snprintf(buf, n, "%u:%02u", (unsigned)(s / 60), (unsigned)(s % 60));
}

// Seek by touching the progress bar. While the finger is down the bar and the elapsed label show
// the target; the seek goes out on release. After it, tickProgress leaves the bar alone until the
// snapshot carries a position stamped after the release (the net task applied the seek) or
// SEEK_HOLD_MAX_MS passed. The override is display-only: net state is never written from here.
constexpr uint32_t SEEK_HOLD_MAX_MS = 5000;
lv_obj_t *g_seekBar = nullptr;   // the bar being dragged, nullptr when idle
int32_t g_seekTargetMs = 0;
String g_seekTrack;              // what the finger pressed on: a seek lands only on that track
bool g_seekHeld = false;
uint32_t g_seekReleasedAt = 0;

bool canSeekNow() {
    return g_s.phase == net::Phase::Playing && g_s.state != "stopped" && g_s.canSeek && g_s.durationMs && !g_demo;
}

String seekTrackKey() { return g_s.zoneName + "\x1f" + g_s.title + "\x1f" + String(g_s.durationMs); }

lv_obj_t *g_seekKnob = nullptr;   // one round marker, moved to whichever bar is being touched

lv_obj_t *seekElapsed(lv_obj_t *bar) { return bar == g_cvBar ? g_cvElapsed : g_elapsed; }

// While the finger is on the bar the target is a visible dot and a bright time; idle, nothing shows.
void endSeekDrag() {
    if (g_seekBar) setTextColour(seekElapsed(g_seekBar), COL_DIM);
    g_seekBar = nullptr;
    if (g_seekKnob) setHidden(g_seekKnob, true);
}

bool seekHolding(uint32_t now) {
    if (g_seekHeld && ((int32_t)(g_s.positionAtMs - g_seekReleasedAt) >= 0 || now - g_seekReleasedAt > SEEK_HOLD_MAX_MS))
        g_seekHeld = false;
    return g_seekBar || g_seekHeld;
}

void showSeekTarget(lv_obj_t *bar, int32_t ms) {
    bool cover = bar == g_cvBar;
    lv_bar_set_value(bar, (int32_t)((int64_t)ms * 1000 / g_s.durationMs), LV_ANIM_OFF);
    char t[12];
    fmtTime(t, sizeof t, ms);
    setText(cover ? g_cvElapsed : g_elapsed, t);
    setTextColour(cover ? g_cvElapsed : g_elapsed, COL_TEXT);
    if (!g_seekKnob) {
        g_seekKnob = lv_obj_create(lv_obj_get_parent(bar));
        lv_obj_remove_style_all(g_seekKnob);
        lv_obj_set_size(g_seekKnob, S(14), S(14));
        lv_obj_set_style_radius(g_seekKnob, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(g_seekKnob, lv_color_hex(COL_ACCENT), 0);
        lv_obj_set_style_bg_opa(g_seekKnob, LV_OPA_COVER, 0);
        lv_obj_set_clickable(g_seekKnob, false);
    }
    if (lv_obj_get_parent(g_seekKnob) != lv_obj_get_parent(bar)) lv_obj_set_parent(g_seekKnob, lv_obj_get_parent(bar));
    lv_area_t a;
    lv_obj_get_coords(bar, &a);
    lv_obj_t *parent = lv_obj_get_parent(bar);
    lv_area_t pa;
    lv_obj_get_coords(parent, &pa);
    int32_t cx = a.x1 + (int32_t)((int64_t)ms * lv_area_get_width(&a) / g_s.durationMs);
    int32_t cy = (a.y1 + a.y2) / 2;
    lv_obj_set_pos(g_seekKnob, cx - pa.x1 - S(7), cy - pa.y1 - S(7));
    setHidden(g_seekKnob, false);
}

void onSeekBar(lv_event_t *e) {
    lv_obj_t *bar = (lv_obj_t *)lv_event_get_target(e);
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_PRESSED) {
        if (!canSeekNow()) return;
        g_seekBar = bar;
        g_seekTrack = seekTrackKey();
    }
    if (g_seekBar != bar) return;
    if (code == LV_EVENT_PRESS_LOST || !canSeekNow() || seekTrackKey() != g_seekTrack) {   // track or zone moved under the finger
        endSeekDrag();
        return;
    }
    lv_indev_t *indev = lv_indev_active();
    if (!indev) return;
    lv_point_t p;
    lv_indev_get_point(indev, &p);
    lv_area_t a;
    lv_obj_get_coords(bar, &a);
    g_seekTargetMs = seekTargetMs(p.x, a.x1, lv_area_get_width(&a), g_s.durationMs);
    showSeekTarget(bar, g_seekTargetMs);
    if (code == LV_EVENT_RELEASED) {
        endSeekDrag();
        g_seekHeld = true;
        g_seekReleasedAt = millis();
        net::seek(g_seekTargetMs);
    }
}

// A finger needs more than 4 px: the hit area grows, the drawing does not. No event bubbling:
// the bar keeps its taps and long presses from the screen's handlers.
void makeSeekable(lv_obj_t *bar) {
    lv_obj_set_clickable(bar, true);
    lv_obj_set_ext_click_area(bar, Y(22));
    for (lv_event_code_t c : {LV_EVENT_PRESSED, LV_EVENT_PRESSING, LV_EVENT_RELEASED, LV_EVENT_PRESS_LOST})
        lv_obj_add_event_cb(bar, onSeekBar, c, nullptr);
}

// Escapes ; , : \ " for the WIFI: QR format.
String qrEscape(const String &v) {
    String o;
    for (size_t i = 0; i < v.length(); i++) {
        char c = v[i];
        if (c == ';' || c == ',' || c == ':' || c == '\\' || c == '"') o += '\\';
        o += c;
    }
    return o;
}

lv_obj_t *textButton(lv_obj_t *parent, const char *text, uint32_t bg, void (*cb)(lv_event_t *));

void buildSetup() {
    g_setup = lv_obj_create(g_scr);
    lv_obj_remove_style_all(g_setup);
    lv_obj_set_size(g_setup, SCREEN_W, SCREEN_H);
    lv_obj_set_style_bg_color(g_setup, lv_color_hex(COL_BG), 0);
    lv_obj_set_style_bg_opa(g_setup, LV_OPA_COVER, 0);
    lv_obj_set_scrollable(g_setup, false);

    lv_obj_t *h = label(g_setup, fonts::lyricsOther, COL_TEXT);
    setText(h, tr(Str::SetupTitle));
    lv_obj_set_pos(h, X(40), Y(24));

    auto qrBlock = [](int x, const char *step) {
        lv_obj_t *qr = lv_qrcode_create(g_setup);
        lv_qrcode_set_size(qr, S(200));
        lv_qrcode_set_dark_color(qr, lv_color_hex(0x000000));
        lv_qrcode_set_light_color(qr, lv_color_hex(0xFFFFFF));
        lv_obj_set_style_border_color(qr, lv_color_hex(0xFFFFFF), 0);
        lv_obj_set_style_border_width(qr, S(8), 0);
        lv_obj_set_pos(qr, X(x), Y(90));
        lv_obj_t *t = label(g_setup, fonts::ui20, COL_MID);
        setText(t, step);
        lv_obj_set_width(t, X(260));
        lv_obj_set_pos(t, X(x) + S(100) - X(130), Y(312));   // centred under the code
        lv_obj_set_style_text_align(t, LV_TEXT_ALIGN_CENTER, 0);
        return qr;
    };
    g_qrWifi = qrBlock(80, tr(Str::SetupStep1));
    g_qrUrl = qrBlock(330, tr(Str::SetupStep2));

    g_setupText = label(g_setup, fonts::ui20, COL_TEXT);
    lv_obj_set_pos(g_setupText, X(580), Y(100));
    lv_obj_set_width(g_setupText, X(200));
    lv_label_set_long_mode(g_setupText, LV_LABEL_LONG_MODE_WRAP);

    // Or without a phone: the networks on screen and a touch keyboard.
    lv_obj_t *here = textButton(g_setup, tr(Str::SetupHere), COL_PRIMARY, [](lv_event_t *) { wifiui::open(); });
    lv_obj_align(here, LV_ALIGN_BOTTOM_MID, 0, -Y(28));
    setHidden(g_setup, true);
}

bool isHidden(lv_obj_t *o) { return lv_obj_is_hidden(o); }

// Shows a popup that may come while the library or the queue is open: those two move to the
// front when they open, and would hide it.
void showOnTop(lv_obj_t *o, bool show = true) {
    if (show && isHidden(o)) lv_obj_move_foreground(o);
    setHidden(o, !show);
}

void touchControls() { g_controlsShownAt = millis(); }

void showControls(bool on) {
    setHidden(g_controls, !on);
    // On the clock face the bar covers the track line and the headlines: they step aside rather
    // than scroll behind the buttons.
    if (g_clock) {
        setHidden(g_clockTrack, on);
        setHidden(g_clockNews, on);
    }
    if (on) touchControls();
    syncSleepTimer();   // the header's ring shows, faint, with the controls
}

lv_obj_t *roundButton(lv_obj_t *parent, const char *symbol, lv_obj_t **iconOut, void (*cb)(lv_event_t *)) {
    lv_obj_t *b = lv_button_create(parent);
    lv_obj_set_size(b, S(76), S(76));
    lv_obj_set_style_radius(b, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(0x232326), 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(COL_ACCENT), LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(b, LV_OPA_40, LV_STATE_DISABLED);
    lv_obj_set_style_shadow_width(b, 0, 0);
    lv_obj_t *l = lv_label_create(b);
    lv_obj_set_style_text_font(l, fonts::icons, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(COL_TEXT), 0);
    setText(l, symbol);
    lv_obj_center(l);
    lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, nullptr);
    if (iconOut) *iconOut = l;
    return b;
}

void onPrev(lv_event_t *) {
    touchControls();
    if (live()) net::control("previous");
}
void onNext(lv_event_t *) {
    touchControls();
    if (live()) net::control("next");
}
void onPlay(lv_event_t *) {
    touchControls();
    // Optimistic icon: the next now-playing poll (≤ 300 ms) confirms or corrects it.
    bool playing = g_s.playing();
    setText(g_playIcon, playing ? LV_SYMBOL_PLAY : LV_SYMBOL_PAUSE);
    if (live()) net::control("playpause");
}
void onVolDown(lv_event_t *) {
    touchControls();
    if (live()) net::volumeStep(-1);
}
void onVolUp(lv_event_t *) {
    touchControls();
    if (live()) net::volumeStep(+1);
}

// The player that switches this zone's hi-fi, empty if none (src/net/hifi.h).
String hifiForZone(const net::ZoneInfo &z) {
    return net::hifi::deviceForZone(net::hifi::parseLinks(settings::hifiLinks()), z.outputIds, z.name, g_s.hifi);
}

// The followed zone's, empty if none.
String hifiForFollowed() {
    if (g_s.zones)
        for (const net::ZoneInfo &z : *g_s.zones)
            if (z.id == g_s.zoneId) return hifiForZone(z);
    return String();
}

int8_t hifiPowerOf(const String &device) {
    for (const net::HifiDevice &d : g_s.hifi)
        if (d.name == device) return d.power;
    return -1;
}

// On: the accent; standby: grey; not known yet: dim.
void colourPower(lv_obj_t *icon, int8_t power) {
    lv_obj_set_style_text_color(icon, lv_color_hex(power == 1 ? COL_ACCENT : power == 0 ? COL_MID : 0x4A4A50), 0);
}

void syncPickerPower() {
    for (const PickerPower &p : g_pickerPower) colourPower(p.icon, hifiPowerOf(p.device));
}

void closePicker() {
    if (!isHidden(g_picker)) net::hifiWatch(false);
    setHidden(g_picker, true);
    if (g_zoneSheet) setHidden(g_zoneSheet, true);
}

// The power button on a zone row: the whole system - player and amplifier - on or off. Off
// pauses the zone first when it is the one followed and plays.
void onZonePower(lv_event_t *e) {
    intptr_t i = (intptr_t)lv_event_get_user_data(e);
    if (!live() || i < 0 || i >= (intptr_t)g_pickerPower.size()) return;
    PickerPower &p = g_pickerPower[i];
    bool on = hifiPowerOf(p.device) != 1;
    if (!on && p.zoneId == g_s.zoneId && g_s.playing()) net::control("pause");
    net::hifiPower(p.device, on);
    colourPower(p.icon, on ? 1 : 0);   // at once; the next poll confirms
    Serial.printf("[ui] %s: switching %s\n", p.device.c_str(), on ? "on" : "off");
}

void onPickZone(lv_event_t *e) {
    intptr_t i = (intptr_t)lv_event_get_user_data(e);
    if (live() && i >= 0 && i < (intptr_t)g_pickerIds.size()) net::selectZone(g_pickerIds[i]);
    closePicker();
    showControls(false);
}

// A zone of the other side: the panel moves there (the music server, or the hi-fi).
void onPickOtherZone(lv_event_t *e) {
    intptr_t i = (intptr_t)lv_event_get_user_data(e);
    if (live() && i >= 0 && i < (intptr_t)g_pickerOtherIds.size()) net::selectOtherZone(g_pickerOtherIds[i]);
    closePicker();
    showControls(false);
}

#if BOARD_HAS_GROUPING
// What a zone row's sheet offers: move the followed zone's music there ("Play here"), play it
// there too (a group), or split the group that zone is.
struct ZoneActs {
    bool move = false, join = false, split = false;
    bool any() const { return move || join || split; }
};
ZoneActs zoneActs(const net::ZoneInfo &z, const net::ZoneInfo *host) {
    ZoneActs a;
    if (!g_s.canQueueAndGroup) return a;
    a.move = host && net::group::canPlayHere(host->id, host->state, z.id);
    a.split = z.outputIds.size() > 1;
    a.join = !a.split && host && z.id != host->id && net::group::canJoin(host->groupable, host->groupableKnown, z.outputIds);
    return a;
}

const net::ZoneInfo *zoneById(const String &id) {
    if (g_s.zones)
        for (const net::ZoneInfo &z : *g_s.zones)
            if (z.id == id) return &z;
    return nullptr;
}

// What a row's first line shows: a group's own speakers ("Kitchen + Dining Room"), not the
// server's "Kitchen + 1"; else the zone's name.
String stationsOf(const net::ZoneInfo &z) { return z.outputNames.length() ? z.outputNames : z.name; }

// The confirmed action (g_actWhat), then back to the music.
void zoneAction() {
    if (live() && g_actZone.length()) {
        if (g_actWhat == 0) {
            Serial.printf("[ui] play here: zone %s\n", g_actZone.c_str());
            net::transferZone(g_actHost, g_actZone);
        } else if (g_actWhat == 1) {
            Serial.printf("[ui] play here too: zone %s\n", g_actZone.c_str());
            net::groupZone(g_actZone, g_actHost);
        } else if (g_actWhat == 2) {
            Serial.printf("[ui] ungroup: zone %s\n", g_actZone.c_str());
            net::groupZone(g_actZone);
        }
    }
    closePicker();   // the zone button shows the new zone once the zone list has it
    showControls(false);
}

// The sheet's buttons hide when they do not apply; their row's flex layout skips hidden ones.
void showSheetButtons(bool move, bool join, bool split, bool confirm) {
    setHidden(g_zoneMove, !move);
    setHidden(g_zoneJoin, !join);
    setHidden(g_zoneSplit, !split);
    setHidden(g_zoneConfirm, !confirm);
}

// The question for one action: what it does, in words, and a "yes" that says which. Nothing is
// sent before that "yes".
void askZone(int what) {
    const net::ZoneInfo *z = zoneById(g_actZone), *host = zoneById(g_actHost);
    if (!z) return;
    g_actWhat = what;
    bool titled = host && host->title.length();
    String music = titled ? i18n::fmt(Str::ZoneQuoted, host->title.c_str()) : String(tr(Str::ZoneTheMusic));
    String here = host ? stationsOf(*host) : String(tr(Str::ZoneThisZone)), there = stationsOf(*z);
    String title, line, yes;
    if (what == 0) {
        title = i18n::fmt(Str::ZoneMoveTitle, there.c_str());
        line = i18n::fmt(Str::ZoneMoveLine, music.c_str(), here.c_str());
        yes = String(LV_SYMBOL_PLAY) + tr(Str::ZoneMoveYes);
    } else if (what == 1) {
        title = i18n::fmt(Str::ZoneJoinTitle, there.c_str());
        line = i18n::fmt(Str::ZoneJoinLine, there.c_str(), here.c_str(), titled ? music.c_str() : tr(Str::ZoneSameMusic));
        yes = String(LV_SYMBOL_PLUS) + tr(Str::ZoneJoinYes);
    } else {
        title = tr(Str::ZoneSplitTitle);
        line = i18n::fmt(Str::ZoneSplitLine, there.c_str());
        yes = tr(Str::Ungroup);
    }
    setText(g_zoneSheetTitle, title.c_str());
    setText(g_zoneSheetLine, line.c_str());
    setText(lv_obj_get_child(g_zoneConfirm, 0), yes.c_str());
    showSheetButtons(false, false, false, true);
    showOnTop(g_zoneSheet);
}

// The row's "•••": the question at once when one action applies, else a choice first.
void openZoneSheet(const String &zoneId) {
    const net::ZoneInfo *z = zoneById(zoneId), *host = zoneById(g_s.zoneId);
    if (!z || !g_zoneSheet) return;
    ZoneActs a = zoneActs(*z, host);
    if (!a.any()) return;
    g_actZone = z->id;
    g_actHost = host ? host->id : String();
    if ((int)a.move + (int)a.join + (int)a.split == 1) {
        askZone(a.move ? 0 : a.join ? 1 : 2);
        return;
    }
    g_actWhat = -1;
    setText(g_zoneSheetTitle, stationsOf(*z).c_str());
    String line;
    if (host && (a.move || a.join)) {
        String music = host->title.length() ? i18n::fmt(Str::ZoneQuoted, host->title.c_str()) : String(tr(Str::ZoneTheMusic));
        line = i18n::format(host->state == "paused" ? tr(Str::ZoneIsPaused) : tr(Str::ZoneIsPlaying), music.c_str(),
                         stationsOf(*host).c_str());
    }
    setText(g_zoneSheetLine, line.c_str());
    showSheetButtons(a.move, a.join, a.split, false);
    showOnTop(g_zoneSheet);
}

void onZoneMore(lv_event_t *e) {
    intptr_t i = (intptr_t)lv_event_get_user_data(e);
    if (i >= 0 && i < (intptr_t)g_pickerIds.size()) openZoneSheet(g_pickerIds[i]);
}
#endif

// A zone's state as one symbol, in a column of its own.
const char *stateSymbol(const String &state) {
    if (state == "playing") return LV_SYMBOL_PLAY;
    if (state == "paused") return LV_SYMBOL_PAUSE;
    if (state == "loading") return LV_SYMBOL_REFRESH;
    return LV_SYMBOL_STOP;
}
uint32_t stateColour(const String &state) {
    return state == "playing" ? COL_ACCENT : state == "stopped" ? 0x4A4A50 : COL_MID;
}

// A round button at the end of a zone row; a tap on it does not pick the zone.
lv_obj_t *rowButton(lv_obj_t *row, const char *text, lv_event_cb_t cb, void *data) {
    lv_obj_t *b = lv_button_create(row);
    lv_obj_set_size(b, S(52), S(40));
    lv_obj_set_style_radius(b, S(20), 0);
    lv_obj_set_style_shadow_width(b, 0, 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(0x2C2C30), 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(0x3A3A40), LV_STATE_PRESSED);
    lv_obj_t *l = label(b, fonts::ui20, COL_MID);
    setText(l, text);
    lv_obj_center(l);
    lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, data);
    return l;
}

// A zone row: [✓] [name, never scrolls] [state] [title - artist, scrolls] [power] [•••].
void fillPicker() {
    lv_obj_clean(g_pickerList);
    g_pickerIds.clear();
    g_pickerOtherIds.clear();
    g_pickerPower.clear();
    bool twoSides = g_s.otherZones && !g_s.otherZones->empty();
    auto heading = [](const String &text) {
        lv_obj_t *h = label(g_pickerList, fonts::ui16, COL_MID);
        lv_obj_set_style_pad_top(h, Y(12), 0);
        lv_obj_set_style_pad_left(h, X(8), 0);
        setText(h, text.c_str());
    };
    // `other`: a zone of the side not in use (Snapshot::otherZones); a tap moves the panel there.
    auto add = [](const String &id, bool current, bool other = false) {
        lv_obj_t *b = lv_button_create(g_pickerList);
        lv_obj_set_width(b, lv_pct(100));
        lv_obj_set_style_radius(b, S(10), 0);
        lv_obj_set_style_shadow_width(b, 0, 0);
        lv_obj_set_style_bg_color(b, lv_color_hex(0x18181B), 0);
        lv_obj_set_style_bg_color(b, lv_color_hex(0x2C2C30), LV_STATE_PRESSED);
        lv_obj_set_style_pad_ver(b, Y(12), 0);
        lv_obj_set_style_pad_left(b, X(12), 0);
        lv_obj_set_style_pad_column(b, X(10), 0);
        lv_obj_set_flex_flow(b, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(b, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_t *tick = label(b, fonts::ui20, COL_ACCENT);
        lv_obj_set_width(tick, X(26));
        setText(tick, current ? LV_SYMBOL_OK : "");
        if (other) {
            lv_obj_add_event_cb(b, onPickOtherZone, LV_EVENT_CLICKED, (void *)(intptr_t)g_pickerOtherIds.size());
            g_pickerOtherIds.push_back(id);
        } else {
            lv_obj_add_event_cb(b, onPickZone, LV_EVENT_CLICKED, (void *)(intptr_t)g_pickerIds.size());
            g_pickerIds.push_back(id);
        }
        return b;
    };
    // One line, cut with "..." when too long: the zone's name must read at a glance.
    auto fixed = [](lv_obj_t *row, const lv_font_t *font, uint32_t colour, int width, const String &text) {
        lv_obj_t *l = label(row, font, colour);
        lv_obj_set_size(l, width, lv_font_get_line_height(font));
        lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
        setText(l, text.c_str());
        return l;
    };
#if BOARD_HAS_GROUPING
    const net::ZoneInfo *host = zoneById(g_s.zoneId);   // the followed zone: what the sheet acts from
#endif
    lv_obj_t *autoRow = add("", !g_s.zonePinned);
    lv_obj_t *autoText = label(autoRow, fonts::ui20, !g_s.zonePinned ? COL_ACCENT : COL_TEXT);
    lv_obj_set_flex_grow(autoText, 1);
    setText(autoText, tr(Str::ZoneFollowAuto));
    // A box that lays out its children but lets a tap through to the row.
    auto box = [](lv_obj_t *parent, lv_flex_flow_t flow) {
        lv_obj_t *o = lv_obj_create(parent);
        lv_obj_remove_style_all(o);
        lv_obj_set_clickable(o, false);
        lv_obj_set_scrollable(o, false);
        lv_obj_set_flex_flow(o, flow);
        lv_obj_set_flex_align(o, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        return o;
    };
    // Two lines: the speakers (never scrolling), then the state and the track (scrolling); on the
    // other side, the service it plays from before the track ("Spotify - ...").
    auto lines = [&box, &fixed](lv_obj_t *row, const net::ZoneInfo &z, uint32_t nameColour) {
        lv_obj_t *col = box(row, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_grow(col, 1);
        lv_obj_set_height(col, LV_SIZE_CONTENT);
        lv_obj_set_style_pad_row(col, Y(4), 0);
        lv_obj_t *name = fixed(col, fonts::ui20, nameColour, 0, stationsOf(z));
        lv_obj_set_width(name, lv_pct(100));
        lv_obj_t *line2 = box(col, LV_FLEX_FLOW_ROW);
        lv_obj_set_size(line2, lv_pct(100), LV_SIZE_CONTENT);
        lv_obj_set_style_pad_column(line2, X(10), 0);
        lv_obj_t *st = label(line2, fonts::ui16, stateColour(z.state));
        setText(st, stateSymbol(z.state));
        lv_obj_t *track = label(line2, fonts::ui16, COL_MID);
        lv_obj_set_flex_grow(track, 1);
        marquee(track);
        String t = z.title;
        if (z.artist.length()) t += String(t.length() ? "  \u2014  " : "") + z.artist;
        if (z.via.length()) t = z.via + (t.length() ? "  \u2014  " + t : String());
        setText(track, t.c_str());
    };
    if (twoSides) heading(g_s.zonesHeading);
    static const std::vector<net::ZoneInfo> NONE;
    for (const net::ZoneInfo &z : g_s.zones ? *g_s.zones : NONE) {
        bool pinned = g_s.zonePinned && z.id == g_s.zoneId;
        lv_obj_t *row = add(z.id, pinned);
        lines(row, z, pinned ? COL_ACCENT : COL_TEXT);
#if BOARD_HAS_GROUPING
        String hifi = hifiForZone(z);
        if (hifi.length()) {   // the system this zone plays on: on / off with one tap
            lv_obj_t *icon = rowButton(row, LV_SYMBOL_POWER, onZonePower, (void *)(intptr_t)g_pickerPower.size());
            colourPower(icon, hifiPowerOf(hifi));
            g_pickerPower.push_back({icon, hifi, z.id});
        }
        if (zoneActs(z, host).any())
            rowButton(row, "\u2022\u2022\u2022", onZoneMore, (void *)(intptr_t)(g_pickerIds.size() - 1));
#endif
    }
    // The side not in use, last: what the panel follows now stays at the top. A tap moves there.
    if (!twoSides) return;
    heading(g_s.otherHeading);
    for (const net::ZoneInfo &z : *g_s.otherZones) lines(add(z.id, false, true), z, COL_MID);
}

void onZone(lv_event_t *) {
    fillPicker();
    setHidden(g_picker, false);
    net::hifiWatch(true);   // the power buttons show what is true now
}

void buildControls() {
    g_controls = lv_obj_create(g_scr);
    lv_obj_remove_style_all(g_controls);
    lv_obj_set_size(g_controls, SCREEN_W, Y(112));
    lv_obj_align(g_controls, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_style_bg_color(g_controls, lv_color_hex(0x0A0A0B), 0);
    lv_obj_set_style_bg_opa(g_controls, LV_OPA_90, 0);
    lv_obj_set_scrollable(g_controls, false);
    lv_obj_set_flex_flow(g_controls, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(g_controls, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    g_btnZone = lv_button_create(g_controls);
    lv_obj_set_size(g_btnZone, X(150), S(64));
    lv_obj_set_style_radius(g_btnZone, S(32), 0);
    lv_obj_set_style_bg_color(g_btnZone, lv_color_hex(0x232326), 0);
    lv_obj_set_style_bg_color(g_btnZone, lv_color_hex(COL_ACCENT), LV_STATE_PRESSED);
    lv_obj_set_style_shadow_width(g_btnZone, 0, 0);
    g_zoneBtnLabel = label(g_btnZone, fonts::ui16, COL_TEXT);
    lv_obj_set_width(g_zoneBtnLabel, X(124));
    marquee(g_zoneBtnLabel);
    lv_obj_set_style_text_align(g_zoneBtnLabel, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_center(g_zoneBtnLabel);
    lv_obj_add_event_cb(g_btnZone, onZone, LV_EVENT_CLICKED, nullptr);

    g_btnPrev = roundButton(g_controls, LV_SYMBOL_PREV, nullptr, onPrev);
    g_btnPlay = roundButton(g_controls, LV_SYMBOL_PLAY, &g_playIcon, onPlay);
    lv_obj_add_event_cb(g_btnPlay, [](lv_event_t *) {   // hold: the sleep timer's page
        lv_indev_t *indev = lv_indev_active();
        if (indev) lv_indev_wait_release(indev);   // no play/pause at the release
        showControls(false);
        openSleepPage();
    }, LV_EVENT_LONG_PRESSED, nullptr);
    g_btnNext = roundButton(g_controls, LV_SYMBOL_NEXT, nullptr, onNext);
    g_btnVolDown = roundButton(g_controls, LV_SYMBOL_MINUS, nullptr, onVolDown);
    g_volLabel = label(g_controls, fonts::ui20, COL_MID);
    lv_obj_set_width(g_volLabel, X(80));
    lv_obj_set_height(g_volLabel, S(64));   // a finger-sized target: a tap opens the volume slider
    lv_obj_set_style_pad_top(g_volLabel, S(20), 0);
    lv_obj_set_clickable(g_volLabel, true);
    lv_obj_add_event_cb(g_volLabel, [](lv_event_t *) {
        showControls(false);
        setHidden(g_volPopup, false);
        syncVolumePopup();
    }, LV_EVENT_CLICKED, nullptr);
    lv_obj_set_style_text_align(g_volLabel, LV_TEXT_ALIGN_CENTER, 0);
    g_btnVolUp = roundButton(g_controls, LV_SYMBOL_PLUS, nullptr, onVolUp);
    if (board::HAS_LIBRARY)   // the music library (search, browse, play)
        roundButton(g_controls, LV_SYMBOL_DIRECTORY, nullptr, [](lv_event_t *) {
            showControls(false);
            libui::open();
        });
    if (board::HAS_QUEUE) {   // what plays next: shown once the source in use offers it
        g_btnQueue = roundButton(g_controls, LV_SYMBOL_AUDIO, nullptr, [](lv_event_t *) {
            showControls(false);
            queueui::open();
        });
        setHidden(g_btnQueue, true);
    }
    roundButton(g_controls, LV_SYMBOL_SETTINGS, nullptr, [](lv_event_t *) {
        showControls(false);
        settingsui::open();
        settingsui::refresh(g_s, g_ota);
    });
    setHidden(g_controls, true);

    // Zone picker: full-screen list.
    g_picker = lv_obj_create(g_scr);
    lv_obj_remove_style_all(g_picker);
    lv_obj_set_size(g_picker, SCREEN_W, SCREEN_H);
    lv_obj_set_style_bg_color(g_picker, lv_color_hex(COL_BG), 0);
    lv_obj_set_style_bg_opa(g_picker, LV_OPA_COVER, 0);
    lv_obj_t *h = label(g_picker, fonts::lyricsOther, COL_TEXT);
    setText(h, "Zone");
    lv_obj_set_pos(h, X(32), Y(20));
    lv_obj_t *close = roundButton(g_picker, LV_SYMBOL_CLOSE, nullptr, [](lv_event_t *) { closePicker(); });
    lv_obj_align(close, LV_ALIGN_TOP_RIGHT, -X(20), Y(12));
    g_pickerList = lv_obj_create(g_picker);
    lv_obj_remove_style_all(g_pickerList);
    lv_obj_set_size(g_pickerList, SCREEN_W - 2 * X(20), Y(370));
    lv_obj_set_pos(g_pickerList, X(20), Y(100));
    lv_obj_set_flex_flow(g_pickerList, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(g_pickerList, Y(8), 0);
    lv_obj_set_scroll_dir(g_pickerList, LV_DIR_VER);
    setHidden(g_picker, true);
}

void onScreenTap(lv_event_t *) {
    if (g_s.portalActive || !isHidden(g_picker)) return;
    showControls(isHidden(g_controls));   // tap toggles the bar
}

void updateControls() {
    setText(g_zoneBtnLabel, g_s.zoneName.length()
                                          ? (String(LV_SYMBOL_LIST " ") + g_s.zoneName).c_str()
                                          : LV_SYMBOL_LIST " Zone");
    bool track = g_s.phase == net::Phase::Playing;
    setText(g_playIcon, g_s.playing() ? LV_SYMBOL_PAUSE : LV_SYMBOL_PLAY);
    // Play also starts a zone with nothing loaded when the server allows it (its queue, or radio).
    bool zone = track || g_s.phase == net::Phase::Idle;
    lv_obj_set_state(g_btnPlay, LV_STATE_DISABLED, !zone || !(g_s.canPlay || g_s.canPause));
    lv_obj_set_state(g_btnPrev, LV_STATE_DISABLED, !track || !g_s.canPrevious);
    lv_obj_set_state(g_btnNext, LV_STATE_DISABLED, !track || !g_s.canNext);

    bool vol = volview::followed(g_s.outputs) >= 0;
    lv_obj_set_state(g_btnVolDown, LV_STATE_DISABLED, !vol);
    lv_obj_set_state(g_btnVolUp, LV_STATE_DISABLED, !vol);
    setText(g_volLabel, volview::barText(g_s.outputs).c_str());
}

const int CV_COVER_X = X(40), CV_COVER_Y = Y(56);
const int CV_COL_X = CV_COVER_X + net::COVER_BIG_PX + X(32), CV_COL_W = SCREEN_W - X(24) - CV_COL_X;

lv_obj_t *boundedLabel(lv_obj_t *parent, const lv_font_t *font, uint32_t colour, int maxLines) {
    lv_obj_t *l = label(parent, font, colour);
    lv_obj_set_width(l, CV_COL_W);
    lv_obj_set_style_max_height(l, maxLines * lv_font_get_line_height(font), 0);
    lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_user_data(l, (void *)(intptr_t)maxLines);   // for setFitText
    return l;
}

lv_obj_t *progressBar(lv_obj_t *parent) {
    lv_obj_t *b = lv_bar_create(parent);
    lv_bar_set_range(b, 0, 1000);
    lv_obj_set_style_bg_color(b, lv_color_hex(0x2E2E32), LV_PART_MAIN);
    lv_obj_set_style_bg_color(b, lv_color_hex(COL_ACCENT), LV_PART_INDICATOR);
    return b;
}

void onLibraryLink(lv_event_t *e);   // defined with the other input handlers, below hasTrack()

// A tappable line of the cover view: wider touch area than the glyphs, accent while pressed.
void libraryLink(lv_obj_t *l, bool album) {
    lv_obj_set_clickable(l, true);
    lv_obj_set_ext_click_area(l, Y(10));
    lv_obj_set_style_text_color(l, lv_color_hex(COL_ACCENT), LV_STATE_PRESSED);
    lv_obj_add_event_cb(l, onLibraryLink, LV_EVENT_CLICKED, (void *)(intptr_t)album);
}

void buildCoverView() {
    g_bigCover = lv_image_create(g_coverView);
    lv_obj_set_pos(g_bigCover, CV_COVER_X, CV_COVER_Y);
    lv_obj_set_size(g_bigCover, net::COVER_BIG_PX, net::COVER_BIG_PX);
    lv_image_set_inner_align(g_bigCover, LV_IMAGE_ALIGN_CENTER);
    lv_obj_set_clickable(g_bigCover, false);
    lv_obj_set_hidden(g_bigCover, true);

    // Right column, top to bottom in a flex column so wrapped titles push the rest down.
    // Budget (348 px): title 2 x 60 + artist 2 x 41 + album 27 + lyric 2 x 27 + gaps fits.
    int barY = CV_COVER_Y + net::COVER_BIG_PX - Y(26);
    lv_obj_t *col = lv_obj_create(g_coverView);
    lv_obj_remove_style_all(col);
    lv_obj_set_pos(col, CV_COL_X, CV_COVER_Y);
    lv_obj_set_size(col, CV_COL_W, barY - Y(10) - CV_COVER_Y);
    lv_obj_set_scrollable(col, false);
    lv_obj_set_clickable(col, false);
    lv_obj_set_flex_flow(col, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(col, Y(10), 0);
    g_cvTitle = boundedLabel(col, fonts::lyricsCurrent, COL_TEXT, 2);
    g_cvArtist = boundedLabel(col, fonts::lyricsOther, COL_MID, 2);
    g_cvAlbum = boundedLabel(col, fonts::ui20, COL_DIM, 1);
    if (board::HAS_LIBRARY) {
        libraryLink(g_cvArtist, false);
        libraryLink(g_cvAlbum, true);
    }
    lv_obj_t *gap = lv_obj_create(col);   // breathing space before the lyric line
    lv_obj_remove_style_all(gap);
    lv_obj_set_size(gap, 1, Y(12));
    g_cvLyric = boundedLabel(col, fonts::ui20, COL_MID, 2);

    g_cvBar = progressBar(g_coverView);
    lv_obj_set_size(g_cvBar, CV_COL_W, S(4));
    lv_obj_set_pos(g_cvBar, CV_COL_X, barY);
    makeSeekable(g_cvBar);
    g_cvElapsed = label(g_coverView, fonts::ui16, COL_DIM);
    lv_obj_set_pos(g_cvElapsed, CV_COL_X, barY + Y(10));
    g_cvTotal = label(g_coverView, fonts::ui16, COL_DIM);
    lv_obj_set_width(g_cvTotal, X(80));
    lv_obj_set_style_text_align(g_cvTotal, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_pos(g_cvTotal, CV_COL_X + CV_COL_W - X(80), barY + Y(10));
}

void buildPageDots() {
    for (int i = 0; i < VIEW_COUNT; i++) {
        lv_obj_t *d = lv_obj_create(g_scr);
        lv_obj_remove_style_all(d);
        lv_obj_set_size(d, S(8), S(8));
        lv_obj_set_style_radius(d, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_opa(d, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(d, lv_color_hex(COL_DIM), 0);
        lv_obj_set_pos(d, SCREEN_W / 2 - VIEW_COUNT * S(7) + S(3) + i * S(14), Y(18));
        lv_obj_set_clickable(d, false);
        g_pageDots[i] = d;
    }
}

void fillClock(bool force);   // below: the clock face's text

// Headlines, read at walking pace: slow enough to follow, fast enough to come round again.
constexpr int NEWS_SPEED_PX_S = 60;

void newsStep(void *obj, int32_t x) { lv_obj_set_x((lv_obj_t *)obj, x); }

void startNews(const char *text) {
    lv_anim_delete(g_clockNews, nullptr);
    lv_label_set_text(g_clockNews, text ? text : "");
    lv_obj_set_width(g_clockNews, LV_SIZE_CONTENT);
    if (!text || !*text) {
        lv_obj_set_x(g_clockNews, SCREEN_W);
        return;
    }
    lv_obj_update_layout(g_clockNews);
    int32_t textW = lv_obj_get_width(g_clockNews);
    int32_t from = SCREEN_W, to = -textW;
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, g_clockNews);
    lv_anim_set_exec_cb(&a, newsStep);
    lv_anim_set_values(&a, from, to);
    lv_anim_set_duration(&a, (uint32_t)((int64_t)(from - to) * 1000 / NEWS_SPEED_PX_S));
    lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
    lv_anim_start(&a);
}

// Anything that takes over the screen: the clock face is a full-screen layer, so unlike the
// other views it would show through all of these.
bool overlayOpen() {
    return settingsui::isOpen() || wifiui::isOpen() || (board::HAS_LIBRARY && libui::isOpen()) ||
           (board::HAS_QUEUE && queueui::isOpen()) ||
           !isHidden(g_picker) || !isHidden(g_volPopup) || !isHidden(g_offPopup) || !isHidden(g_codePopup) ||
           !isHidden(g_slpPopup) || !isHidden(g_wakePopup) || !isHidden(g_ringPopup) || !isHidden(g_musicEdit) || !isHidden(g_otaConfirm) || !isHidden(g_otaProgress);
}

// The clock face is shown when the panel has gone quiet, and whenever it is the chosen view.
bool clockWanted() {
    if (overlayOpen()) return false;
    if (g_view == View::Clock && !g_s.portalActive && !g_demo) return true;
    time_t t = time(nullptr);
    struct tm lt;
    localtime_r(&t, &lt);
    bool timeKnown = lt.tm_year + 1900 >= 2025;   // SNTP has answered
    return settings::clock() && timeKnown && g_screen == Screen::Dimmed && !g_s.playing() && !g_demo &&
           !g_s.portalActive;
}

void showView(View v) {
    g_view = v;
    setHidden(g_lyricsView, v != View::Lyrics);
    setHidden(g_coverView, v != View::Cover);
    if (v == View::Clock) fillClock(true);
    setHidden(g_clock, !clockWanted());
    for (int i = 0; i < VIEW_COUNT; i++) {
        lv_color_t c = lv_color_hex(i == (int)v ? COL_TEXT : COL_DIM);
        if (!lv_color_eq(lv_obj_get_style_bg_color(g_pageDots[i], LV_PART_MAIN), c))
            lv_obj_set_style_bg_color(g_pageDots[i], c, 0);
    }
    g_lastProgress = 0;   // refresh the visible bar now
}

String trackKey() { return g_s.title + "\n" + g_s.artist; }

bool hasTrack() {
    bool bad = g_s.phase == net::Phase::WifiFailed || g_s.phase == net::Phase::CompanionError;
    return g_s.phase == net::Phase::Playing || (g_s.title.length() && bad);
}

bool noLyrics() {
    return g_s.lyricsStatus == net::LyricsStatus::NotFound || g_s.lyricsStatus == net::LyricsStatus::Instrumental ||
           g_s.lyricsStatus == net::LyricsStatus::Error;
}

// What the panel knows, handed to viewchoice::wanted() (src/app/view_choice.h, host-tested).
View wantedView() {
    return viewchoice::wanted(hasTrack(), noLyrics(), settings::view(), g_overrideTrack == trackKey(), g_overrideView);
}

void applyView() {
    if (g_demo) return;
    View v = wantedView();
    if (v != g_view) showView(v);
}

// A user choice (swipe or console). Saved only when the track has lyrics: that is a real
// choice between lyrics and cover, not a way around the automatic cover view.
void chooseView(View v) {
    if (hasTrack() && noLyrics() && !g_demo) {
        g_overrideTrack = trackKey();
        g_overrideView = v;
    } else {
        settings::setView((uint8_t)v);
    }
    showView(v);
}

// Cover view: the artist line opens that artist in the library, the album line its track list.
// A swipe that started on the line is not a tap: onGesture waits for the release, so no click.
void onLibraryLink(lv_event_t *e) {
    bool album = (bool)(intptr_t)lv_event_get_user_data(e);
    if (!board::HAS_LIBRARY || g_demo || g_s.portalActive || overlayOpen() || !hasTrack()) return;
    const String &name = album ? g_s.album : g_s.artist;
    if (!name.length()) return;
    libui::openFind(album, name, g_s.artist);
}

// Gestures bubble up to the screen from any child, a popup's slider included: with anything open
// on top, a horizontal drag belongs to it, not to the view underneath.
void onGesture(lv_event_t *) {
    lv_indev_t *indev = lv_indev_active();
    if (!indev || g_s.portalActive || overlayOpen()) return;
    if (seekHolding(millis())) return;   // a drag on the bar is not a swipe
    lv_dir_t dir = lv_indev_get_gesture_dir(indev);
    if (dir != LV_DIR_LEFT && dir != LV_DIR_RIGHT) return;
    // No click at the end of a swipe, on the screen or on a button the finger started on.
    lv_indev_wait_release(indev);
    if (!hasTrack() && !g_demo) return;
    int step = dir == LV_DIR_LEFT ? 1 : VIEW_COUNT - 1;
    chooseView((View)(((int)g_view + step) % VIEW_COUNT));
}

void backlightExec(void *, int32_t v);

lv_obj_t *textButton(lv_obj_t *parent, const char *text, uint32_t bg, void (*cb)(lv_event_t *)) {
    lv_obj_t *b = lv_button_create(parent);
    lv_obj_set_style_radius(b, S(28), 0);
    lv_obj_set_style_shadow_width(b, 0, 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(bg), 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(COL_ACCENT), LV_STATE_PRESSED);
    lv_obj_set_style_pad_hor(b, X(28), 0);
    lv_obj_set_style_pad_ver(b, Y(14), 0);
    lv_obj_t *l = label(b, fonts::ui20, COL_TEXT);
    setText(l, text);
    lv_obj_center(l);
    lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, nullptr);
    return b;
}

lv_obj_t *fullScreen(lv_opa_t opa) {
    lv_obj_t *o = lv_obj_create(g_scr);
    lv_obj_remove_style_all(o);
    lv_obj_set_size(o, SCREEN_W, SCREEN_H);
    lv_obj_set_style_bg_color(o, lv_color_hex(COL_BG), 0);
    lv_obj_set_style_bg_opa(o, opa, 0);
    lv_obj_set_scrollable(o, false);
    lv_obj_set_clickable(o, true);   // modal: nothing underneath gets the touch
    lv_obj_set_hidden(o, true);
    return o;
}

// The popup's rows follow the zone's outputs: one row each, with a slider for an absolute volume
// ("number" / "db") or - / + for an incremental one, its value, and its own mute. One output gives
// the box its usual height; a group grows it, and past three rows the list scrolls.
const int VOL_ROW_H = 96, VOL_HEAD_H = 60, VOL_FOOT_H = 64, VOL_ROWS_SHOWN = 3;

const net::OutputInfo *outputById(const String &id) {
    for (const net::OutputInfo &o : g_s.outputs)
        if (o.id == id) return &o;
    return nullptr;
}

void sendRowVolume(VolRow &r, bool released) {
    const net::OutputInfo *o = outputById(r.id);
    if (!o || !r.slider) return;
    r.touchedAt = millis();
    float v = volview::sliderToVolume(*o, lv_slider_get_value(r.slider));
    setText(r.value, volview::text(v, *o).c_str());
    if (released || millis() - r.sentAt >= 250) {   // at most 4 requests a second while dragging
        r.sentAt = millis();
        r.dirty = false;
        if (live()) net::volumeSet(v, r.id.c_str());
    } else {
        r.dirty = true;
    }
}

void onVolRowSlider(lv_event_t *e) {
    VolRow &r = g_volRows[(intptr_t)lv_event_get_user_data(e)];
    sendRowVolume(r, lv_event_get_code(e) == LV_EVENT_RELEASED);
}

void onVolRowStep(lv_event_t *e) {
    intptr_t v = (intptr_t)lv_event_get_user_data(e);   // row * 2 + (up ? 1 : 0)
    VolRow &r = g_volRows[v >> 1];
    if (live()) net::volumeStep((v & 1) ? +1 : -1, r.id.c_str());
}

void onVolRowMute(lv_event_t *e) {
    VolRow &r = g_volRows[(intptr_t)lv_event_get_user_data(e)];
    const net::OutputInfo *o = outputById(r.id);
    if (o && live()) net::mute(!o->muted, r.id.c_str());
}

// A small round button in a row: - / + of an incremental output, and every row's mute.
lv_obj_t *rowButton(lv_obj_t *parent, const char *symbol, void (*cb)(lv_event_t *), intptr_t data) {
    lv_obj_t *b = lv_button_create(parent);
    lv_obj_set_size(b, S(52), S(52));
    lv_obj_set_style_radius(b, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_shadow_width(b, 0, 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(0x2C2C30), 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(COL_ACCENT), LV_STATE_PRESSED);
    lv_obj_set_style_bg_color(b, lv_color_hex(COL_ACCENT), LV_STATE_CHECKED);
    lv_obj_t *l = label(b, fonts::ui20, COL_TEXT);
    setText(l, symbol);
    lv_obj_center(l);
    lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, (void *)data);
    return b;
}

void buildVolumeRows() {
    for (VolRow &r : g_volRows) lv_obj_delete(r.row);
    g_volRows.clear();
    int n = 0;
    for (const net::OutputInfo &o : g_s.outputs) if (volview::hasVolume(o)) n++;
    int shown = n < VOL_ROWS_SHOWN ? n : VOL_ROWS_SHOWN;
    int boxH = VOL_HEAD_H + VOL_ROW_H * (shown ? shown : 1) + VOL_FOOT_H;   // 220 for one output
    // One output: its row is the whole box, so the value, slider and buttons sit where they
    // always did; a group stacks a row per output under the title.
    bool one = n == 1;
    int rowH = one ? boxH : VOL_ROW_H;
    lv_obj_set_height(g_volBox, Y(boxH));
    lv_obj_set_size(g_volList, X(680), one ? Y(boxH) : Y(VOL_ROW_H * shown));
    lv_obj_set_pos(g_volList, 0, one ? 0 : Y(VOL_HEAD_H));
    for (const net::OutputInfo &o : g_s.outputs) {
        if (!volview::hasVolume(o)) continue;
        intptr_t i = g_volRows.size();
        VolRow r;
        r.id = o.id;
        r.row = lv_obj_create(g_volList);
        lv_obj_remove_style_all(r.row);
        lv_obj_set_size(r.row, X(680), Y(rowH));
        lv_obj_set_scrollable(r.row, false);
        lv_obj_set_clickable(r.row, false);   // the title and the buttons under it stay reachable
        if (n > 1) {   // alone, the title already names the output
            r.name = label(r.row, fonts::ui16, COL_MID);
            lv_obj_set_width(r.name, X(300));
            lv_label_set_long_mode(r.name, LV_LABEL_LONG_MODE_DOTS);
            lv_obj_set_pos(r.name, X(28), Y(4));
            setText(r.name, o.name.c_str());
        }
        r.value = label(r.row, n > 1 ? fonts::ui20 : fonts::lyricsOther, COL_TEXT);
        lv_obj_set_width(r.value, X(160));
        lv_obj_set_style_text_align(r.value, LV_TEXT_ALIGN_RIGHT, 0);
        lv_obj_align(r.value, LV_ALIGN_TOP_RIGHT, -X(28), one ? Y(14) : Y(2));
        if (volview::hasAbsolute(o)) {
            r.slider = lv_slider_create(r.row);
            lv_obj_set_size(r.slider, one ? X(600) : X(520), S(22));
            if (one) lv_obj_align(r.slider, LV_ALIGN_TOP_MID, 0, Y(90));
            else lv_obj_align(r.slider, LV_ALIGN_LEFT_MID, X(40), Y(12));
            lv_obj_set_style_bg_color(r.slider, lv_color_hex(COL_ACCENT), LV_PART_INDICATOR);
            lv_obj_set_style_bg_color(r.slider, lv_color_hex(COL_TEXT), LV_PART_KNOB);
            lv_obj_set_style_pad_all(r.slider, S(10), LV_PART_KNOB);
            lv_slider_set_range(r.slider, 0, volview::sliderMax(o));
            lv_obj_add_event_cb(r.slider, onVolRowSlider, LV_EVENT_VALUE_CHANGED, (void *)i);
            lv_obj_add_event_cb(r.slider, onVolRowSlider, LV_EVENT_RELEASED, (void *)i);
        } else {
            lv_obj_t *down = rowButton(r.row, LV_SYMBOL_MINUS, onVolRowStep, i * 2);
            lv_obj_t *up = rowButton(r.row, LV_SYMBOL_PLUS, onVolRowStep, i * 2 + 1);
            if (one) {
                lv_obj_align(down, LV_ALIGN_TOP_MID, -X(40), Y(80));
                lv_obj_align(up, LV_ALIGN_TOP_MID, X(40), Y(80));
            } else {
                lv_obj_align(down, LV_ALIGN_LEFT_MID, X(40), Y(12));
                lv_obj_align(up, LV_ALIGN_LEFT_MID, X(112), Y(12));
            }
        }
        if (n > 1) {
            r.mute = rowButton(r.row, LV_SYMBOL_MUTE, onVolRowMute, i);
            lv_obj_align(r.mute, LV_ALIGN_RIGHT_MID, -X(28), Y(12));
        }
        g_volRows.push_back(r);
    }
    // The single-output popup keeps its Mute text button bottom-left, beside Done.
    setHidden(lv_obj_get_child(g_volBox, 2), n != 1);
}

bool volumeRowsStale() {
    size_t k = 0;
    for (const net::OutputInfo &o : g_s.outputs) {
        if (!volview::hasVolume(o)) continue;
        if (k >= g_volRows.size() || g_volRows[k].id != o.id) return true;
        k++;
    }
    return k != g_volRows.size();
}

void syncVolumePopup() {
    if (isHidden(g_volPopup)) return;
    if (volview::followed(g_s.outputs) < 0) {
        setHidden(g_volPopup, true);
        return;
    }
    if (volumeRowsStale()) buildVolumeRows();
    bool one = g_volRows.size() == 1;
    const net::OutputInfo *first = one ? outputById(g_volRows[0].id) : nullptr;
    setText(g_volTitle, i18n::fmt(Str::VolumeTitle, one && first ? first->name.c_str() : g_s.zoneName.c_str()).c_str());
    for (VolRow &r : g_volRows) {
        const net::OutputInfo *o = outputById(r.id);
        if (!o) continue;
        if (r.mute) lv_obj_set_state(r.mute, LV_STATE_CHECKED, o->muted);
        // Don't fight the finger: follow the zone only when the user is not adjusting it.
        bool touching = r.slider && (lv_obj_has_state(r.slider, LV_STATE_PRESSED) || millis() - r.touchedAt < 1500);
        if (touching) continue;
        if (r.slider) lv_slider_set_value(r.slider, volview::sliderPos(*o), LV_ANIM_OFF);
        setText(r.value, o->muted ? tr(Str::Muted) : volview::hasAbsolute(*o) ? volview::text(o->value, *o).c_str() : "");
    }
    if (one && first) {   // the text Mute button of the single-output popup
        lv_obj_t *mute = lv_obj_get_child(g_volBox, 2);
        setText(lv_obj_get_child(mute, 0), first->muted ? (String(LV_SYMBOL_VOLUME_MAX) + tr(Str::UnmuteButton)).c_str()
                                                        : (String(LV_SYMBOL_MUTE) + tr(Str::MuteButton)).c_str());
    }
}

lv_obj_t *popupBox(int h) {
    lv_obj_t *dim = fullScreen(LV_OPA_70);
    lv_obj_add_event_cb(dim, [](lv_event_t *e) {   // tap outside the box closes it
        if (lv_event_get_target(e) == lv_event_get_current_target(e)) setHidden((lv_obj_t *)lv_event_get_current_target(e), true);
    }, LV_EVENT_CLICKED, nullptr);
    lv_obj_t *box = lv_obj_create(dim);
    lv_obj_remove_style_all(box);
    lv_obj_set_size(box, X(680), Y(h));
    lv_obj_align(box, LV_ALIGN_BOTTOM_MID, 0, -Y(24));
    lv_obj_set_style_bg_color(box, lv_color_hex(0x18181B), 0);
    lv_obj_set_style_bg_opa(box, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(box, S(16), 0);
    lv_obj_set_scrollable(box, false);
    lv_obj_set_clickable(box, true);
    return box;
}

void buildVolumePopup() {
    g_volBox = popupBox(VOL_HEAD_H + VOL_ROW_H + VOL_FOOT_H);   // 220: one output
    g_volPopup = lv_obj_get_parent(g_volBox);
    g_volTitle = label(g_volBox, fonts::ui20, COL_MID);   // child 0
    lv_obj_set_width(g_volTitle, X(460));
    lv_label_set_long_mode(g_volTitle, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_pos(g_volTitle, X(28), Y(22));
    g_volList = lv_obj_create(g_volBox);   // child 1: the rows, scrolling past three
    lv_obj_remove_style_all(g_volList);
    lv_obj_set_scroll_dir(g_volList, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(g_volList, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_set_flex_flow(g_volList, LV_FLEX_FLOW_COLUMN);
    lv_obj_t *mute = textButton(g_volBox, tr(Str::Mute), 0x232326, [](lv_event_t *) {   // child 2
        if (g_volRows.size() != 1) return;
        const net::OutputInfo *o = outputById(g_volRows[0].id);
        if (o && live()) net::mute(!o->muted, o->id.c_str());
    });
    lv_obj_align(mute, LV_ALIGN_BOTTOM_LEFT, X(28), -Y(20));
    g_volDone = textButton(g_volBox, tr(Str::Done), COL_PRIMARY, [](lv_event_t *) { setHidden(g_volPopup, true); });
    lv_obj_align(g_volDone, LV_ALIGN_BOTTOM_RIGHT, -X(28), -Y(20));
}

int32_t effectiveOffset() {
    // The local value wins while it is being edited or saved, then the companion's.
    if (g_offsetTrack == trackKey() && (g_offsetPending || millis() - g_offsetChangedAt < 5000)) return g_offsetLocal;
    return g_s.offsetMs;
}

void showOffset() {
    int32_t v = effectiveOffset();
    if (v == 0) setText(g_offValue, tr(Str::InSync));
    else setText(g_offValue, i18n::format(v > 0 ? tr(Str::OffsetLater) : tr(Str::OffsetEarlier), fabsf(v / 1000.0f)).c_str());
}

void stepOffset(int32_t delta) {
    int32_t base = effectiveOffset();
    g_offsetTrack = trackKey();
    g_offsetLocal = delta ? base + delta : 0;
    if (g_offsetLocal > 10000) g_offsetLocal = 10000;
    if (g_offsetLocal < -10000) g_offsetLocal = -10000;
    g_offsetChangedAt = millis();
    g_offsetPending = true;
    g_shownIndex = INT32_MIN;   // re-place the lyrics now
    showOffset();
}

void buildOffsetPopup() {
    lv_obj_t *box = popupBox(200);
    g_offPopup = lv_obj_get_parent(box);
    lv_obj_t *t = label(box, fonts::ui20, COL_MID);
    setText(t, tr(Str::OffsetTitle));
    lv_obj_set_pos(t, X(28), Y(22));
    g_offValue = label(box, fonts::lyricsOther, COL_TEXT);
    lv_obj_align(g_offValue, LV_ALIGN_TOP_RIGHT, -X(28), Y(14));
    lv_obj_t *row = lv_obj_create(box);
    lv_obj_remove_style_all(row);
    lv_obj_set_size(row, X(640), Y(80));
    lv_obj_align(row, LV_ALIGN_BOTTOM_MID, 0, -Y(14));
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_scrollable(row, false);
    textButton(row, tr(Str::Earlier), 0x232326, [](lv_event_t *) { stepOffset(-250); });
    textButton(row, tr(Str::Later), 0x232326, [](lv_event_t *) { stepOffset(+250); });
    textButton(row, tr(Str::Reset), 0x232326, [](lv_event_t *) { stepOffset(0); });
    textButton(row, tr(Str::Done), COL_PRIMARY, [](lv_event_t *) { setHidden(g_offPopup, true); });
}

// ---- Sleep timer: the header's ring and its page ----

lv_obj_t *ringArc(lv_obj_t *parent, int32_t size, int32_t width) {
    lv_obj_t *a = lv_arc_create(parent);
    lv_obj_set_size(a, size, size);
    lv_obj_remove_style(a, nullptr, LV_PART_KNOB);
    lv_obj_remove_flag(a, LV_OBJ_FLAG_CLICKABLE);
    lv_arc_set_rotation(a, 270);
    lv_arc_set_bg_angles(a, 0, 360);
    lv_arc_set_range(a, 0, 1000);
    lv_arc_set_value(a, 0);
    lv_obj_set_style_arc_width(a, width, LV_PART_MAIN);
    lv_obj_set_style_arc_width(a, width, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(a, lv_color_hex(0x3A3A3E), LV_PART_MAIN);
    lv_obj_set_style_arc_color(a, lv_color_hex(COL_ACCENT), LV_PART_INDICATOR);
    lv_obj_set_style_pad_all(a, 0, 0);
    lv_obj_center(a);
    return a;
}

void openSleepPage() {
    showControls(false);
    setHidden(g_slpPopup, false);
    syncSleepTimer();
}

void buildSleepButton() {
    g_sleepBtn = lv_obj_create(g_scr);
    lv_obj_remove_style_all(g_sleepBtn);
    lv_obj_set_size(g_sleepBtn, S(30), S(30));
    lv_obj_set_scrollable(g_sleepBtn, false);
    lv_obj_set_ext_click_area(g_sleepBtn, S(14));   // a finger, not a fingertip
    g_sleepArc = ringArc(g_sleepBtn, S(30), S(3));
    g_sleepBtnLabel = label(g_sleepBtn, fonts::ui16, COL_TEXT);
    lv_obj_center(g_sleepBtnLabel);
    lv_obj_add_event_cb(g_sleepBtn, [](lv_event_t *) { openSleepPage(); }, LV_EVENT_SHORT_CLICKED, nullptr);
    // A hold starts last night's timer again (its duration; the options are saved anyway), without
    // looking: the ring fills, nothing opens.
    lv_obj_add_event_cb(g_sleepBtn, [](lv_event_t *) {
        lv_indev_t *indev = lv_indev_active();
        if (indev) lv_indev_wait_release(indev);
        uint16_t last = settings::timerLast();
        if (g_s.sleepSet || !last || !live()) return;
        net::sleepTimer(last, settings::timerSong());
        Serial.printf("[ui] sleep timer: %u min again\n", (unsigned)last);
    }, LV_EVENT_LONG_PRESSED, nullptr);
    lv_obj_set_hidden(g_sleepBtn, true);
    // A wake-up is set: a bell and its time, faint, in the header; a tap opens its page.
    g_wakeBadge = label(g_scr, fonts::ui16, COL_MID);
    lv_obj_set_ext_click_area(g_wakeBadge, S(14));
    lv_obj_add_flag(g_wakeBadge, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(g_wakeBadge, [](lv_event_t *) { openWakePage(); }, LV_EVENT_CLICKED, nullptr);
    lv_obj_set_hidden(g_wakeBadge, true);
}

void buildSleepPage() {
    lv_obj_t *box = popupBox(SLEEP_PAGE_H);
    g_slpBox = box;
    g_slpPopup = lv_obj_get_parent(box);
    lv_obj_t *t = label(box, fonts::ui20, COL_MID);
    setText(t, tr(Str::SleepTimer));
    lv_obj_set_pos(t, X(28), Y(22));
    // Bedtime in one place: the morning's wake-up, one tap away.
    lv_obj_t *wake = textButton(box, "", 0x232326, [](lv_event_t *) { openWakePage(); });
    lv_obj_set_style_pad_ver(wake, Y(6), 0);
    lv_obj_set_style_pad_hor(wake, X(16), 0);
    g_slpWakeLabel = lv_obj_get_child(wake, 0);
    lv_obj_set_style_text_font(g_slpWakeLabel, fonts::ui16, 0);
    lv_obj_align(wake, LV_ALIGN_TOP_RIGHT, -X(28), Y(14));
    // Left: the ring, the minutes left in it.
    lv_obj_t *ring = lv_obj_create(box);
    lv_obj_remove_style_all(ring);
    lv_obj_set_size(ring, S(150), S(150));
    lv_obj_set_pos(ring, X(36), Y(66));
    g_slpArc = ringArc(ring, S(150), S(10));
    // Turned with a finger: the band of the ring and a finger's width around it take the touch,
    // the minutes in the middle do not. The number follows the finger; the release sets the timer
    // (back to 0 stops it). A touch that does not move the dial changes nothing.
    lv_obj_add_flag(g_slpArc, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_ext_click_area(g_slpArc, S(22));
    lv_arc_set_range(g_slpArc, 0, SLEEP_DIAL_MAX_MIN);
    lv_obj_set_style_bg_color(g_slpArc, lv_color_hex(COL_TEXT), LV_PART_KNOB);
    lv_obj_set_style_bg_opa(g_slpArc, LV_OPA_COVER, LV_PART_KNOB);
    lv_obj_set_style_radius(g_slpArc, LV_RADIUS_CIRCLE, LV_PART_KNOB);
    lv_obj_set_style_pad_all(g_slpArc, S(4), LV_PART_KNOB);
    lv_obj_add_event_cb(g_slpArc, [](lv_event_t *) {
        g_slpDialing = true;
        g_slpDialMoved = false;
    }, LV_EVENT_PRESSED, nullptr);
    lv_obj_add_event_cb(g_slpArc, [](lv_event_t *) {
        g_slpDialMoved = true;
        int32_t m = dialMinutes(lv_arc_get_value(g_slpArc));
        setText(g_slpBig, m ? String(m).c_str() : tr(Str::SlpOffBig));
        setText(g_slpUnit, m ? "min" : "");
        setText(g_slpState, m ? i18n::fmt(Str::SlpPauseIn, (int)m).c_str() : tr(Str::SlpOffDot));
    }, LV_EVENT_VALUE_CHANGED, nullptr);
    auto dialDone = [](lv_event_t *) {
        if (!g_slpDialing) return;
        g_slpDialing = false;
        if (!g_slpDialMoved || !live() || g_s.sleepPausing) {
            syncSleepTimer();
            return;
        }
        int32_t m = dialMinutes(lv_arc_get_value(g_slpArc));
        lv_arc_set_value(g_slpArc, m);
        if (m) {
            net::sleepTimer((uint16_t)m, settings::timerSong());
            settings::setTimerLast((uint16_t)m);   // what a hold on the header's ring starts again
        } else if (g_s.sleepSet) {
            net::sleepTimer(0, false);
        }
        Serial.printf("[ui] sleep timer dialled: %ld min\n", (long)m);
    };
    lv_obj_add_event_cb(g_slpArc, dialDone, LV_EVENT_RELEASED, nullptr);
    lv_obj_add_event_cb(g_slpArc, dialDone, LV_EVENT_PRESS_LOST, nullptr);
    // Graduations just inside the band, at 15, 30, 60 and 90 minutes: the duration reads at a
    // glance while turning, without aiming at the number. Dots, not lines (LV_USE_LINE is off).
    // The four marks are fixed angles on the 2-hour face (45, 90, 180 and 270 degrees clockwise from
    // the top), so their offsets are written out rather than computed with trigonometry.
    const int32_t r = S(75) - S(10) - S(8), rd = r * 707 / 1000, d = S(5);
    const lv_point_t marks[] = {{rd, -rd}, {r, 0}, {0, r}, {-r, 0}};   // 15, 30, 60, 90 min
    static_assert(SLEEP_DIAL_MAX_MIN == 120, "the marks assume a 2-hour face");
    for (const lv_point_t &m : marks) {
        lv_obj_t *dot = lv_obj_create(ring);
        lv_obj_remove_style_all(dot);
        lv_obj_remove_flag(dot, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_size(dot, d, d);
        lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(dot, lv_color_hex(0x6A6A70), 0);
        lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
        lv_obj_align(dot, LV_ALIGN_CENTER, m.x, m.y);
    }
    g_slpBig = label(ring, fonts::lyricsCurrent, COL_TEXT);
    lv_obj_align(g_slpBig, LV_ALIGN_CENTER, 0, -S(8));
    g_slpUnit = label(ring, fonts::ui16, COL_MID);
    lv_obj_align(g_slpUnit, LV_ALIGN_CENTER, 0, S(26));
    // Right: what it will do, the durations, the song switch.
    const int32_t rx = X(226), rw = X(680) - rx - X(28);
    g_slpState = label(box, fonts::ui20, COL_TEXT);
    lv_obj_set_width(g_slpState, rw);
    lv_label_set_long_mode(g_slpState, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_pos(g_slpState, rx, Y(66));
    lv_obj_t *chips = lv_obj_create(box);
    lv_obj_remove_style_all(chips);
    lv_obj_set_size(chips, rw, S(52));
    lv_obj_set_pos(chips, rx, Y(106));
    lv_obj_set_scrollable(chips, false);
    lv_obj_set_flex_flow(chips, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(chips, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    for (int i = 0; i < 5; i++) {
        int m = SLEEP_CHOICES_MIN[i];
        lv_obj_t *c = textButton(chips, String(m).c_str(), 0x232326, [](lv_event_t *e) {
            int minutes = (int)(intptr_t)lv_obj_get_user_data((lv_obj_t *)lv_event_get_current_target(e));
            if (!live()) return;
            net::sleepTimer(minutes, settings::timerSong());
            settings::setTimerLast((uint16_t)minutes);   // what a hold on the header's ring starts again
        });
        g_slpChips[i] = c;
        lv_obj_set_style_border_color(c, lv_color_hex(COL_ACCENT), 0);
        lv_obj_set_style_border_width(c, 0, 0);
        lv_obj_set_style_pad_hor(c, 0, 0);
        lv_obj_set_width(c, (rw - 4 * X(10)) / 5);
        lv_obj_set_user_data(c, (void *)(intptr_t)m);
    }
    lv_obj_t *songText = label(box, fonts::ui16, COL_MID);
    setText(songText, tr(Str::SlpSong));
    lv_obj_set_pos(songText, rx, Y(186));
    auto sw = [](lv_obj_t *box, int y) {
        lv_obj_t *w = lv_switch_create(box);
        lv_obj_set_size(w, S(56), S(30));
        lv_obj_set_style_bg_color(w, lv_color_hex(COL_ACCENT), LV_PART_INDICATOR | LV_STATE_CHECKED);
        lv_obj_align(w, LV_ALIGN_TOP_RIGHT, -X(28), Y(y));
        return w;
    };
    lv_obj_t *darkText = label(box, fonts::ui16, COL_MID);
    setText(darkText, tr(Str::SlpDark));
    lv_obj_set_pos(darkText, rx, Y(232));
    g_slpDark = sw(box, 226);
    lv_obj_set_state(g_slpDark, LV_STATE_CHECKED, settings::timerDark());
    lv_obj_add_event_cb(g_slpDark, [](lv_event_t *e) {
        settings::setTimerDark(lv_obj_has_state((lv_obj_t *)lv_event_get_target(e), LV_STATE_CHECKED));
    }, LV_EVENT_VALUE_CHANGED, nullptr);
    g_slpHifiText = label(box, fonts::ui16, COL_MID);
    setText(g_slpHifiText, tr(Str::SlpHifiOff));
    lv_obj_set_pos(g_slpHifiText, rx, Y(278));
    g_slpHifi = sw(box, 272);
    lv_obj_set_state(g_slpHifi, LV_STATE_CHECKED, settings::timerHifiOff());
    lv_obj_add_event_cb(g_slpHifi, [](lv_event_t *e) {
        settings::setTimerHifiOff(lv_obj_has_state((lv_obj_t *)lv_event_get_target(e), LV_STATE_CHECKED));
    }, LV_EVENT_VALUE_CHANGED, nullptr);
    setHidden(g_slpHifiText, true);
    setHidden(g_slpHifi, true);
    g_slpSong = sw(box, 180);
    lv_obj_add_event_cb(g_slpSong, [](lv_event_t *e) {
        bool on = lv_obj_has_state((lv_obj_t *)lv_event_get_target(e), LV_STATE_CHECKED);
        settings::setTimerSong(on);   // the next timers
        if (g_s.sleepSet) net::sleepFinishSong(on);   // and this one
    }, LV_EVENT_VALUE_CHANGED, nullptr);
    // Bottom: more time, stop, done.
    g_slpMore = textButton(box, tr(Str::SlpMore), 0x232326, [](lv_event_t *) {
        if (live()) net::sleepExtend(SLEEP_EXTEND_MIN);
    });
    lv_obj_align(g_slpMore, LV_ALIGN_BOTTOM_LEFT, rx, -Y(20));
    g_slpStop = textButton(box, tr(Str::Stop), 0x232326, [](lv_event_t *) {
        if (live()) net::sleepTimer(0, false);
    });
    lv_obj_align_to(g_slpStop, g_slpMore, LV_ALIGN_OUT_RIGHT_MID, X(12), 0);
    lv_obj_t *done = textButton(box, tr(Str::Done), COL_PRIMARY, [](lv_event_t *) { setHidden(g_slpPopup, true); });
    lv_obj_align(done, LV_ALIGN_BOTTOM_RIGHT, -X(28), -Y(20));
}

// "7:30" or "off", in the panel's language; wakeText() is the log's.
String wakeLabel() {
    if (!settings::wakeOn()) return tr(Str::WakeOffLower);
    char buf[48];
    snprintf(buf, sizeof buf, "%u:%02u%s", (unsigned)(settings::wakeMinute() / 60),
             (unsigned)(settings::wakeMinute() % 60), settings::wakeSkip() ? tr(Str::WakeSkippedSuffix) : "");
    return buf;
}

String wakeText() {
    if (!settings::wakeOn()) return "off";
    char buf[32];
    snprintf(buf, sizeof buf, "%u:%02u%s", (unsigned)(settings::wakeMinute() / 60),
             (unsigned)(settings::wakeMinute() % 60), settings::wakeSkip() ? " skipped" : "");
    return buf;
}

// A day of the month as a date writes it: "1er" in French.
String dayOfMonth(int mday) { return mday == 1 ? String(tr(Str::DayOne)) : String(mday); }

// "Saturday 7 November", in the panel's language.
String clockDate(int wday, int mday, int mon) {
    return i18n::item(Str::DayNames, wday) + " " + dayOfMonth(mday) + " " + i18n::item(Str::MonthNames, mon);
}

// The wake-up's next ring if it is within a day ("7:30"), for the clock face; "" otherwise.
String wakeSoon(const struct tm &lt) {
    uint16_t m = settings::wakeMinute();
    if (net::wake::msToRing(lt, settings::wakeOn(), m, settings::wakeDays()) < 0) return "";
    char buf[24];
    snprintf(buf, sizeof buf, "%u:%02u%s", (unsigned)(m / 60), (unsigned)(m % 60), settings::wakeSkip() ? tr(Str::WakeSoonSkipped) : "");
    return buf;
}

void syncWakeNext();

// `turnOn`: a time or days just picked mean "wake me then", as on a phone; only the switch
// itself turns it off (a time set with the switch left off read as set, and never rang).
void saveWake(bool turnOn = false) {
    if (turnOn) lv_obj_add_state(g_wakeOn, LV_STATE_CHECKED);
    uint16_t minute = (uint16_t)(lv_roller_get_selected(g_wakeHour) * 60 + lv_roller_get_selected(g_wakeMin) * 5);
    uint8_t days = settings::wakeDays();
    for (int i = 0; i < 4; i++)
        if (lv_obj_has_state(g_wakeDayBtn[i], LV_STATE_CHECKED)) days = WAKE_DAYS[i];
    bool on = lv_obj_has_state(g_wakeOn, LV_STATE_CHECKED);
    settings::setWake(on, minute, days);
    if (on && !settings::wakeZoneId().length() && g_s.zoneId.length())   // none chosen: this zone
        settings::setWakeZone(g_s.zoneId, g_s.zoneName);
    Serial.printf("[ui] wake-up %s, %s, zone \"%s\"\n", wakeText().c_str(), net::wake::daysText(days),
                  settings::wakeZoneName().c_str());
    syncWakeNext();
}

// The page's top line, in words: when it rings next, or why it will not.
void syncWakeNext() {
    time_t t = time(nullptr);
    struct tm lt;
    localtime_r(&t, &lt);
    uint16_t m = settings::wakeMinute();
    uint8_t days = settings::wakeDays();
    bool skip = settings::wakeSkip();
    int d = net::wake::daysToRing(lt, settings::wakeOn(), m, days, skip);
    String line;
    if (!settings::wakeOn()) {
        line = tr(Str::WakeOffSwitch);
    } else if (lt.tm_year + 1900 < 2025) {
        line = tr(Str::WakeWaitTime);
    } else if (d < 0) {
        line = skip ? tr(Str::WakeSkippedNoRing) : tr(Str::WakeNoDay);
    } else {
        String when;
        struct tm at = lt;
        at.tm_mday += d;
        at.tm_isdst = -1;
        mktime(&at);   // normalises the day, the month and the weekday
        if (d == 0) when = tr(Str::Today);
        else if (d == 1) when = tr(Str::Tomorrow);
        else if (d < 7) when = i18n::item(Str::DayNamesInLine, at.tm_wday);
        else when = i18n::item(Str::DayNamesInLine, at.tm_wday) + " " + dayOfMonth(at.tm_mday) + " " +
                    i18n::item(Str::MonthShort, at.tm_mon);
        if (skip) line = tr(Str::WakeNextSkippedPrefix);
        line += i18n::fmt(Str::WakeRingsAt, when.c_str(), (unsigned)(m / 60), (unsigned)(m % 60));
        if (days & net::wake::ONCE) line += tr(Str::WakeThenOff);
    }
    setText(g_wakeNext, line.c_str());
}

// The wake level of the wake-up's zone (src/net/wake_alarm.h): "Volume up to 4: forget", or the
// volume it finds when none is kept.
void syncWakeVolume() {
    String zoneId = settings::wakeZoneId().length() ? settings::wakeZoneId() : g_s.zoneId;
    std::vector<String> ids;
    if (g_s.zones)
        for (const net::ZoneInfo &z : *g_s.zones)
            if (z.id == zoneId) ids = z.outputIds;
    String level = net::wake::levelText(net::wake::parseLevels(settings::wakeLevels()), ids);
    setText(g_wakeVolLabel, (String(LV_SYMBOL_VOLUME_MAX "  ") +
                             (level.length() ? i18n::fmt(Str::WakeUpTo, level.c_str()) : String(tr(Str::WakeUpToFound)))).c_str());
    lv_obj_t *skip = lv_obj_get_parent(g_wakeSkipLabel);   // beside "Skip", whose text changes
    lv_obj_update_layout(skip);
    lv_obj_align_to(lv_obj_get_parent(g_wakeVolLabel), skip, LV_ALIGN_OUT_RIGHT_MID, X(12), 0);
}

void syncWakeSkip() {
    setText(g_wakeSkipLabel, settings::wakeSkip() ? tr(Str::WakeSkipUndo) : tr(Str::WakeSkipNext));
    syncWakeVolume();
    syncWakeNext();
    String m = settings::wakeMusic();
    String label = String(LV_SYMBOL_AUDIO "  ") + (m.length() ? m : String(tr(Str::WakeZoneHad)));
    if (settings::wakeRadio().length()) label += tr(Str::WakeRadioBackup);   // set on the page or the console
    setText(g_wakeMusicLabel, label.c_str());
}

void closeMusicEdit(bool save) {
    if (save) {
        String m = lv_textarea_get_text(g_musicTa);
        m.trim();
        settings::setWakeMusic(m);
        Serial.printf("[ui] wake-up music: %s\n", m.length() ? m.c_str() : "what the zone had");
    }
    keyboard::focus(g_musicTa, false);
    setHidden(g_musicEdit, true);
    syncWakeSkip();
}

void buildMusicEdit() {
    g_musicEdit = fullScreen(LV_OPA_COVER);
    lv_obj_t *t = label(g_musicEdit, fonts::ui20, COL_MID);
    setText(t, tr(Str::WakeMusicPrompt));
    lv_obj_set_pos(t, X(28), Y(22));
    g_musicTa = lv_textarea_create(g_musicEdit);
    lv_textarea_set_one_line(g_musicTa, true);
    lv_textarea_set_placeholder_text(g_musicTa, tr(Str::WakeMusicEmpty));
    lv_obj_set_width(g_musicTa, SCREEN_W - 2 * X(28));
    lv_obj_set_pos(g_musicTa, X(28), Y(64));
    lv_obj_set_style_text_font(g_musicTa, fonts::ui20, 0);
    lv_obj_t *kb = keyboard::create(g_musicEdit, g_musicTa, Y(260));
    lv_obj_add_event_cb(kb, [](lv_event_t *) { closeMusicEdit(true); }, LV_EVENT_READY, nullptr);
    lv_obj_add_event_cb(kb, [](lv_event_t *) { closeMusicEdit(false); }, LV_EVENT_CANCEL, nullptr);
}

void openMusicEdit() {
    lv_textarea_set_text(g_musicTa, settings::wakeMusic().c_str());
    setHidden(g_musicEdit, false);
    keyboard::focus(g_musicTa, true);
}

// Every zone the wake-up can play in: the followed side's, then the other side's (a HEOS player
// while the music server is followed, or the reverse).
std::vector<net::ZoneInfo> wakeZones() {
    std::vector<net::ZoneInfo> all;
    if (g_s.zones) all.insert(all.end(), g_s.zones->begin(), g_s.zones->end());
    if (g_s.otherZones) all.insert(all.end(), g_s.otherZones->begin(), g_s.otherZones->end());
    return all;
}

// The zones the wake-up can play, with the chosen one selected (or the followed one).
void fillWakeZones() {
    g_wakeZoneIds.clear();
    String opts;
    int sel = -1;
    String id = settings::wakeZoneId(), name = settings::wakeZoneName();
    std::vector<net::ZoneInfo> zones = wakeZones();
    if (!zones.empty()) {
        int found = net::wake::findZone(zones, id.length() ? id : g_s.zoneId, id.length() ? name : g_s.zoneName);
        for (const net::ZoneInfo &z : zones) {
            if ((int)g_wakeZoneIds.size() == found) sel = found;
            opts += (opts.length() ? "\n" : "") + z.name;
            g_wakeZoneIds.push_back(z.id);
        }
    }
    if (sel < 0 && name.length()) {   // gone for now (offline): still shown, still chosen
        opts += (opts.length() ? "\n" : "") + name + tr(Str::NotFoundSuffix);
        g_wakeZoneIds.push_back(id);
        sel = (int)g_wakeZoneIds.size() - 1;
    }
    if (!opts.length()) opts = tr(Str::NoZone);
    lv_dropdown_set_options(g_wakeZone, opts.c_str());
    if (sel >= 0) lv_dropdown_set_selected(g_wakeZone, sel);
}

void syncWakePage() {
    lv_obj_set_state(g_wakeOn, LV_STATE_CHECKED, settings::wakeOn());
    lv_roller_set_selected(g_wakeHour, settings::wakeMinute() / 60, LV_ANIM_OFF);
    lv_roller_set_selected(g_wakeMin, (settings::wakeMinute() % 60 + 2) / 5 % 12, LV_ANIM_OFF);
    for (int i = 0; i < 4; i++)
        lv_obj_set_state(g_wakeDayBtn[i], LV_STATE_CHECKED, settings::wakeDays() == WAKE_DAYS[i]);
    fillWakeZones();
    syncWakeSkip();
}

void openWakePage() {
    showControls(false);
    syncWakePage();
    setHidden(g_wakePopup, false);
}

lv_obj_t *wakeRoller(lv_obj_t *box, const char *options, int32_t x) {
    lv_obj_t *r = lv_roller_create(box);
    lv_roller_set_options(r, options, LV_ROLLER_MODE_INFINITE);
    lv_roller_set_visible_row_count(r, 3);
    lv_obj_set_width(r, X(96));
    lv_obj_set_pos(r, x, Y(66));
    lv_obj_set_style_text_font(r, fonts::lyricsOther, 0);
    lv_obj_set_style_text_color(r, lv_color_hex(COL_DIM), 0);
    lv_obj_set_style_bg_color(r, lv_color_hex(0x18181B), 0);
    lv_obj_set_style_border_width(r, 0, 0);
    lv_obj_set_style_bg_color(r, lv_color_hex(0x232326), LV_PART_SELECTED);
    lv_obj_set_style_text_color(r, lv_color_hex(COL_TEXT), LV_PART_SELECTED);
    lv_obj_set_style_text_font(r, fonts::lyricsOther, LV_PART_SELECTED);
    lv_obj_set_style_radius(r, S(12), LV_PART_SELECTED);
    lv_obj_add_event_cb(r, [](lv_event_t *) { saveWake(true); }, LV_EVENT_VALUE_CHANGED, nullptr);
    return r;
}

void buildWakePage() {
    lv_obj_t *box = popupBox(340);
    g_wakePopup = lv_obj_get_parent(box);
    lv_obj_t *t = label(box, fonts::ui20, COL_MID);
    setText(t, tr(Str::WakeUp));
    lv_obj_set_pos(t, X(28), Y(22));
    g_wakeOn = lv_switch_create(box);
    lv_obj_set_size(g_wakeOn, S(56), S(30));
    lv_obj_set_style_bg_color(g_wakeOn, lv_color_hex(COL_ACCENT), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_align(g_wakeOn, LV_ALIGN_TOP_RIGHT, -X(28), Y(18));
    lv_obj_add_event_cb(g_wakeOn, [](lv_event_t *) { saveWake(); }, LV_EVENT_VALUE_CHANGED, nullptr);
    // When it rings next, in words: the days alone left "Mon-Fri" open to reading as "once".
    g_wakeNext = label(box, fonts::ui16, COL_MID);
    lv_obj_set_width(g_wakeNext, X(680) - X(28) - S(56) - X(16) - X(140));
    lv_label_set_long_mode(g_wakeNext, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_style_text_align(g_wakeNext, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_align(g_wakeNext, LV_ALIGN_TOP_RIGHT, -(X(28) + S(56) + X(16)), Y(24));
    String hours, minutes;   // the rollers copy their options
    for (int h = 0; h < 24; h++) hours += (h ? "\n" : "") + String(h);
    for (int m = 0; m < 60; m += 5) minutes += String(m ? "\n" : "") + (m < 10 ? "0" : "") + String(m);
    g_wakeHour = wakeRoller(box, hours.c_str(), X(36));
    lv_obj_t *colon = label(box, fonts::lyricsCurrent, COL_TEXT);
    setText(colon, ":");
    g_wakeMin = wakeRoller(box, minutes.c_str(), X(36) + X(96) + X(28));
    lv_obj_align_to(colon, g_wakeHour, LV_ALIGN_OUT_RIGHT_MID, X(8), -S(4));
    // The days, and what it does.
    const int32_t rx = X(300), rw = X(680) - rx - X(28);
    lv_obj_t *row = lv_obj_create(box);
    lv_obj_remove_style_all(row);
    lv_obj_set_size(row, rw, S(52));
    lv_obj_set_pos(row, rx, Y(70));
    lv_obj_set_scrollable(row, false);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    const char *names[] = {tr(Str::WakeOnce), tr(Str::WakeDaily), tr(Str::WakeWeekdays), tr(Str::WakeWeekends)};
    for (int i = 0; i < 4; i++) {
        lv_obj_t *b = textButton(row, names[i], 0x232326, [](lv_event_t *e) {
            lv_obj_t *me = (lv_obj_t *)lv_event_get_current_target(e);
            for (lv_obj_t *o : g_wakeDayBtn) lv_obj_set_state(o, LV_STATE_CHECKED, o == me);
            saveWake(true);
        });
        lv_obj_set_style_pad_hor(b, 0, 0);
        lv_obj_set_width(b, (rw - 3 * X(8)) / 4);
        lv_obj_set_style_bg_color(b, lv_color_hex(COL_PRIMARY), LV_STATE_CHECKED);
        lv_obj_set_style_text_font(lv_obj_get_child(b, 0), fonts::ui16, 0);
        g_wakeDayBtn[i] = b;
    }
    // The zone it plays in.
    g_wakeZone = lv_dropdown_create(box);
    lv_obj_set_size(g_wakeZone, rw, LV_SIZE_CONTENT);
    lv_obj_set_pos(g_wakeZone, rx, Y(134));
    lv_obj_set_style_text_font(g_wakeZone, fonts::ui20, 0);
    lv_obj_set_style_bg_color(g_wakeZone, lv_color_hex(0x232326), 0);
    lv_obj_set_style_text_color(g_wakeZone, lv_color_hex(COL_TEXT), 0);
    lv_obj_set_style_border_width(g_wakeZone, 0, 0);
    lv_obj_set_style_radius(g_wakeZone, S(12), 0);
    lv_obj_t *list = lv_dropdown_get_list(g_wakeZone);
    lv_obj_set_style_text_font(list, fonts::ui20, 0);
    lv_obj_set_style_bg_color(list, lv_color_hex(0x232326), 0);
    lv_obj_set_style_text_color(list, lv_color_hex(COL_TEXT), 0);
    lv_obj_add_event_cb(g_wakeZone, [](lv_event_t *) {
        uint32_t i = lv_dropdown_get_selected(g_wakeZone);
        if (i >= g_wakeZoneIds.size()) return;
        for (const net::ZoneInfo &z : wakeZones())
            if (z.id == g_wakeZoneIds[i]) {
                settings::setWakeZone(z.id, z.name);
                Serial.printf("[ui] wake-up zone \"%s\"\n", z.name.c_str());
            }
        syncWakeVolume();
    }, LV_EVENT_VALUE_CHANGED, nullptr);
    // What it plays: found by name at the time, else what the zone had.
    lv_obj_t *music = textButton(box, "", 0x232326, [](lv_event_t *) { openMusicEdit(); });
    lv_obj_set_width(music, rw);
    lv_obj_set_style_pad_hor(music, X(16), 0);
    lv_obj_set_pos(music, rx, Y(192));
    g_wakeMusicLabel = lv_obj_get_child(music, 0);
    lv_obj_set_width(g_wakeMusicLabel, rw - 2 * X(16));
    lv_label_set_long_mode(g_wakeMusicLabel, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_style_text_font(g_wakeMusicLabel, fonts::ui16, 0);
    // Not tomorrow (a day off), without turning it off.
    lv_obj_t *skip = textButton(box, "", 0x232326, [](lv_event_t *) {
        settings::setWakeSkip(!settings::wakeSkip());
        syncWakeSkip();
    });
    g_wakeSkipLabel = lv_obj_get_child(skip, 0);
    lv_obj_set_style_text_font(g_wakeSkipLabel, fonts::ui16, 0);
    lv_obj_align(skip, LV_ALIGN_BOTTOM_LEFT, X(36), -Y(20));
    // The volume it rises to (kept from a hand on the volume during a wake-up); a tap forgets it.
    lv_obj_t *vol = textButton(box, "", 0x232326, [](lv_event_t *) {
        if (!settings::wakeLevels().length()) return;
        settings::setWakeLevels("");
        Serial.println("[ui] wake level forgotten: the next wake-up rises to the volume it finds");
        syncWakeVolume();
    });
    g_wakeVolLabel = lv_obj_get_child(vol, 0);
    lv_obj_set_style_text_font(g_wakeVolLabel, fonts::ui16, 0);
    lv_obj_t *done = textButton(box, tr(Str::Done), COL_PRIMARY, [](lv_event_t *) {
        setHidden(g_wakePopup, true);
        syncSleepTimer();
    });
    lv_obj_align(done, LV_ALIGN_BOTTOM_RIGHT, -X(28), -Y(20));
}

void buildRingPopup() {
    lv_obj_t *box = popupBox(200);
    g_ringPopup = lv_obj_get_parent(box);
    lv_obj_t *t = label(box, fonts::lyricsCurrent, COL_TEXT);
    setText(t, tr(Str::GoodMorning));
    lv_obj_set_pos(t, X(28), Y(22));
    lv_obj_t *sub = label(box, fonts::ui16, COL_MID);
    setText(sub, tr(Str::WakePlaying));
    lv_obj_set_pos(sub, X(30), Y(84));
    lv_obj_t *stop = textButton(box, tr(Str::Stop), COL_PRIMARY, [](lv_event_t *) {
        net::wakeStop();
        setHidden(g_ringPopup, true);
    });
    lv_obj_align(stop, LV_ALIGN_BOTTOM_RIGHT, -X(28), -Y(20));
    lv_obj_t *keep = textButton(box, tr(Str::LetItPlay), 0x232326, [](lv_event_t *) { setHidden(g_ringPopup, true); });
    lv_obj_align_to(keep, stop, LV_ALIGN_OUT_LEFT_MID, -X(12), 0);
}

#if BOARD_HAS_GROUPING
// The zone row's sheet (openZoneSheet): its buttons hide when they do not apply; the row's flex
// layout skips hidden ones.
void buildZoneSheet() {
    lv_obj_t *box = popupBox(220);
    g_zoneSheet = lv_obj_get_parent(box);
    g_zoneSheetTitle = label(box, fonts::lyricsOther, COL_TEXT);
    lv_obj_set_size(g_zoneSheetTitle, X(620), lv_font_get_line_height(fonts::lyricsOther));
    lv_label_set_long_mode(g_zoneSheetTitle, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_pos(g_zoneSheetTitle, X(28), Y(20));
    g_zoneSheetLine = label(box, fonts::ui16, COL_MID);
    lv_obj_set_size(g_zoneSheetLine, X(620), 2 * lv_font_get_line_height(fonts::ui16));   // wraps on two
    lv_label_set_long_mode(g_zoneSheetLine, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_pos(g_zoneSheetLine, X(30), Y(72));
    lv_obj_t *row = lv_obj_create(box);
    lv_obj_remove_style_all(row);
    lv_obj_set_size(row, X(624), LV_SIZE_CONTENT);
    lv_obj_align(row, LV_ALIGN_BOTTOM_MID, 0, -Y(20));
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(row, X(12), 0);
    // The choice (when more than one action applies): each button asks its own question.
    g_zoneMove = textButton(row, (String(LV_SYMBOL_PLAY) + tr(Str::ZoneMoveHere)).c_str(), 0x232326,
                            [](lv_event_t *) { askZone(0); });
    g_zoneJoin = textButton(row, (String(LV_SYMBOL_PLUS) + tr(Str::ZonePlayHereToo)).c_str(), 0x232326,
                            [](lv_event_t *) { askZone(1); });
    g_zoneSplit = textButton(row, tr(Str::Ungroup), 0x232326, [](lv_event_t *) { askZone(2); });
    // The question's "yes": the only button that sends anything.
    g_zoneConfirm = textButton(row, "", COL_PRIMARY, [](lv_event_t *) { zoneAction(); });
    lv_obj_t *gap = lv_obj_create(row);   // pushes Cancel to the right
    lv_obj_remove_style_all(gap);
    lv_obj_set_height(gap, 1);
    lv_obj_set_flex_grow(gap, 1);
    textButton(row, tr(Str::Cancel), 0x232326, [](lv_event_t *) { setHidden(g_zoneSheet, true); });
    setHidden(g_zoneSheet, true);
}
#endif

// The banner comes with the wake-up and goes with it.
void syncRing() {
    if (g_s.wakeRinging == g_sawRinging) return;
    g_sawRinging = g_s.wakeRinging;
    if (g_demo) return;
    if (g_s.wakeRinging) showControls(false);
    showOnTop(g_ringPopup, g_s.wakeRinging);
}

// Header ring and page from the snapshot; every second while anything shows.
void syncSleepTimer() {
    if (!g_sleepBtn) return;
    uint32_t now = millis();
    bool set = g_s.sleepSet;
    int32_t left = set && g_s.sleepEndsAtMs ? (int32_t)(g_s.sleepEndsAtMs - now) : 0;
    if (left < 0) left = 0;
    int32_t span = (int32_t)(g_s.sleepEndsAtMs - g_s.sleepFromMs);
    int32_t frac = set && !g_s.sleepWaitsSong && !g_s.sleepPausing && span > 0 ? (int32_t)((int64_t)left * 1000 / span) : 0;
    String mins = String((left + 59999) / 60000);
    const char *inRing = !set                ? "zz"
                         : g_s.sleepPausing   ? LV_SYMBOL_PAUSE
                         : g_s.sleepWaitsSong ? LV_SYMBOL_AUDIO
                                              : mins.c_str();

    // The header: while a timer runs, or faint while the controls are up (to start one). An error
    // or the pairing hint has the header's right side to itself for a few seconds.
    bool header = !g_s.portalActive && !g_errorShown && !g_hintShown;
    bool on = (set || !isHidden(g_controls)) && header;
    setHidden(g_sleepBtn, !on);
    // On the right, left of the bars or of the status words ("paused"): the middle has the page
    // dots and the left the zone's name, which can be long.
    int32_t right = X(24);
    if (!lv_obj_has_flag(g_eq, LV_OBJ_FLAG_HIDDEN)) {
        right += lv_obj_get_width(g_eq) + S(14);
    } else if (const char *st = lv_label_get_text(g_status); st && *st) {
        lv_point_t size;
        lv_text_get_size(&size, st, lv_obj_get_style_text_font(g_status, LV_PART_MAIN), 0, 0,
                         LV_COORD_MAX, LV_TEXT_FLAG_NONE);
        right += size.x + S(14);
    }
    lv_obj_update_layout(g_zone);
    const int32_t zoneY = lv_obj_get_y(g_zone), zoneH = lv_obj_get_height(g_zone);
    if (on) {
        lv_arc_set_value(g_sleepArc, frac);
        setText(g_sleepBtnLabel, inRing);
        setTextColour(g_sleepBtnLabel, set ? COL_TEXT : COL_DIM);
        lv_obj_set_style_opa(g_sleepBtn, set ? LV_OPA_COVER : LV_OPA_70, 0);
        lv_obj_align(g_sleepBtn, LV_ALIGN_TOP_RIGHT, -right, zoneY + (zoneH - S(30)) / 2);
        right += S(30) + S(14);
    }
    // The wake-up's bell, left of the ring: whenever one is set to ring, so a glance says so.
    time_t t = time(nullptr);
    struct tm lt;
    localtime_r(&t, &lt);
    bool wake = header && net::wake::daysToRing(lt, settings::wakeOn(), settings::wakeMinute(),
                                                  settings::wakeDays(), settings::wakeSkip()) >= 0;
    setHidden(g_wakeBadge, !wake);
    if (wake) {
        char buf[24];
        snprintf(buf, sizeof buf, LV_SYMBOL_BELL " %u:%02u", (unsigned)(settings::wakeMinute() / 60),
                 (unsigned)(settings::wakeMinute() % 60));
        setText(g_wakeBadge, buf);
        lv_obj_update_layout(g_wakeBadge);
        lv_obj_align(g_wakeBadge, LV_ALIGN_TOP_RIGHT, -right, zoneY + (zoneH - lv_obj_get_height(g_wakeBadge)) / 2);
    }

    // The page.
    if (isHidden(g_slpPopup)) return;
    setText(g_slpWakeLabel, i18n::fmt(Str::SlpWake, wakeLabel().c_str()).c_str());
    if (g_slpDialing) return;   // the finger's number stays until the release
    // The dial shows the minutes left on its two-hour face (a 90-minute timer starts three
    // quarters round); time up and waiting for the song's end, it is empty.
    int32_t dial = set && !g_s.sleepWaitsSong && !g_s.sleepPausing ? (left + 59999) / 60000 : 0;
    lv_arc_set_value(g_slpArc, dial > SLEEP_DIAL_MAX_MIN ? SLEEP_DIAL_MAX_MIN : dial);
    setText(g_slpBig, !set ? tr(Str::SlpOffBig) : g_s.sleepPausing ? LV_SYMBOL_PAUSE : g_s.sleepWaitsSong ? LV_SYMBOL_AUDIO : mins.c_str());
    setText(g_slpUnit, set && !g_s.sleepPausing && !g_s.sleepWaitsSong ? "min" : "");
    uint16_t last = settings::timerLast();
    for (int i = 0; i < 5; i++)
        lv_obj_set_style_border_width(g_slpChips[i], SLEEP_CHOICES_MIN[i] == last ? S(2) : 0, 0);
    int minsLeft = (int)((left + 59999) / 60000);
    String state = !set && last      ? i18n::fmt(Str::SlpOffLast, (int)last)
                   : !set            ? String(tr(Str::SlpTurnRing))
                   : g_s.sleepPausing   ? String(tr(Str::SlpPausingBack))
                   : g_s.sleepWaitsSong ? String(tr(Str::SlpOnceSongEnds))
                   : g_s.sleepFinishSong ? i18n::fmt(Str::SlpPauseInAfter, minsLeft)
                                         : i18n::fmt(Str::SlpPauseIn, minsLeft);
    setText(g_slpState, state.c_str());
    setHidden(g_slpMore, !set || g_s.sleepPausing);
    setHidden(g_slpStop, !set || g_s.sleepPausing);
    bool song = set ? g_s.sleepFinishSong : settings::timerSong();
    if (lv_obj_has_state(g_slpSong, LV_STATE_CHECKED) != song) lv_obj_set_state(g_slpSong, LV_STATE_CHECKED, song);
    if (lv_obj_has_state(g_slpDark, LV_STATE_CHECKED) != settings::timerDark())
        lv_obj_set_state(g_slpDark, LV_STATE_CHECKED, settings::timerDark());
    bool hifi = hifiForFollowed().length() > 0;
    if (hifi == isHidden(g_slpHifi)) {   // the zone switches a hi-fi: one more row
        setHidden(g_slpHifi, !hifi);
        setHidden(g_slpHifiText, !hifi);
        lv_obj_set_height(g_slpBox, Y(SLEEP_PAGE_H + (hifi ? SLEEP_HIFI_ROW_H : 0)));
        lv_obj_update_layout(g_slpBox);   // "Stop" sits next to "+15 min", which just moved down
        lv_obj_align_to(g_slpStop, g_slpMore, LV_ALIGN_OUT_RIGHT_MID, X(12), 0);
    }
    if (lv_obj_has_state(g_slpHifi, LV_STATE_CHECKED) != settings::timerHifiOff())
        lv_obj_set_state(g_slpHifi, LV_STATE_CHECKED, settings::timerHifiOff());
}

void onLongPress(lv_event_t *) {
    lv_indev_t *indev = lv_indev_active();
    if (g_view != View::Lyrics || g_s.portalActive || overlayOpen()) return;
    if (g_s.lyricsStatus != net::LyricsStatus::Found || !g_s.lyrics || !g_s.lyrics->synced) return;
    if (indev) lv_indev_wait_release(indev);   // no tap (controls toggle) at the release
    showControls(false);
    showOffset();
    setHidden(g_offPopup, false);
}

// Sends the pending volume drag and the offset once the user paused.
void tickPopups(uint32_t now) {
    for (VolRow &r : g_volRows)
        if (r.dirty && now - r.sentAt >= 250) sendRowVolume(r, true);
    if (g_offsetPending && now - g_offsetChangedAt >= 800) {
        g_offsetPending = false;
        if (g_offsetTrack == trackKey() && live()) net::setOffset(g_offsetLocal);
    }
    if (!isHidden(g_offPopup)) showOffset();
}

void buildCodePopup() {
    g_codePopup = fullScreen(LV_OPA_90);
    lv_obj_t *t = label(g_codePopup, fonts::ui20, COL_MID);
    lv_obj_set_width(t, X(640));
    lv_label_set_long_mode(t, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_style_text_align(t, LV_TEXT_ALIGN_CENTER, 0);
    // The same code guards the settings page and a firmware upload, and tells apart two panels
    // on one network: it is shown here and nowhere else.
    setText(t, tr(Str::CodePrompt));
    lv_obj_align(t, LV_ALIGN_CENTER, 0, -Y(110));
    g_codeValue = label(g_codePopup, fonts::clock, COL_TEXT);
    lv_obj_align(g_codeValue, LV_ALIGN_CENTER, 0, Y(10));
    // Which panel is asking. Several screens on one network draw six digits that look alike, and
    // the browser cannot tell you which one lit up: this name is also the page's heading and the
    // mDNS name, so the two sides can be matched.
    g_codeName = label(g_codePopup, fonts::ui20, COL_MID);
    lv_obj_align(g_codeName, LV_ALIGN_CENTER, 0, Y(100));
    lv_obj_t *cancel = textButton(g_codePopup, tr(Str::Cancel), 0x232326, [](lv_event_t *) { webupdate::cancelCode(); });
    lv_obj_align(cancel, LV_ALIGN_CENTER, 0, Y(150));
}

void tickCode() {
    if (g_demo) return;
    uint32_t code = webupdate::activeCode();
    if (code == g_shownCode) return;
    g_shownCode = code;
    if (code) {
        char buf[12];
        snprintf(buf, sizeof buf, "%06u", (unsigned)code);
        setText(g_codeValue, buf);
        setText(g_codeName, net::displayName().c_str());
        g_activeAt = millis();   // wake the screen: the user is in front of it
        settingsui::closePageQr();   // the QR that opened the page would hide the code
    }
    showOnTop(g_codePopup, code != 0);
}

void buildClock() {
    g_clock = lv_obj_create(g_scr);
    lv_obj_remove_style_all(g_clock);
    lv_obj_set_size(g_clock, SCREEN_W, SCREEN_H);
    lv_obj_set_style_bg_color(g_clock, lv_color_hex(0x05070A), 0);
    lv_obj_set_style_bg_opa(g_clock, LV_OPA_80, 0);
    lv_obj_set_scrollable(g_clock, false);
    lv_obj_set_clickable(g_clock, false);   // a tap goes through: it wakes the screen as usual
    g_clockTime = label(g_clock, fonts::clock, COL_TEXT);
    lv_obj_align(g_clockTime, LV_ALIGN_CENTER, 0, -Y(40));
    g_clockDate = label(g_clock, fonts::lyricsOther, COL_MID);
    lv_obj_align(g_clockDate, LV_ALIGN_CENTER, 0, Y(70));
    // Under the date: the weather, when a place is set. One line, so the clock stays the face.
    g_clockWeather = label(g_clock, fonts::ui20, COL_DIM);
    lv_obj_set_width(g_clockWeather, X(760));
    lv_obj_set_style_text_align(g_clockWeather, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_long_mode(g_clockWeather, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_align(g_clockWeather, LV_ALIGN_CENTER, 0, Y(120));

    g_clockTrack = label(g_clock, fonts::ui20, COL_DIM);
    lv_obj_set_width(g_clockTrack, X(700));
    marquee(g_clockTrack);
    lv_obj_set_style_text_align(g_clockTrack, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(g_clockTrack, LV_ALIGN_BOTTOM_MID, 0, -Y(76));

    // Headlines slide along the bottom edge. Not with the marquee the titles use: LVGL caps a
    // scroll at ten seconds however long the text is, so a line of headlines would race past.
    // This one is animated by hand, at a speed that does not depend on its length.
    g_clockNews = label(g_clock, fonts::ui20, COL_DIM);
    lv_label_set_long_mode(g_clockNews, LV_LABEL_LONG_MODE_CLIP);
    lv_obj_set_pos(g_clockNews, SCREEN_W, SCREEN_H - Y(46));
    lv_obj_set_hidden(g_clock, true);
    // Under the controls bar, not over it: built later, the face's dark veil covered the bar (it
    // read dimmer than on the other views) and the headlines scrolled across its buttons.
    lv_obj_move_to_index(g_clock, (int32_t)lv_obj_get_index(g_controls));
}

void buildOta() {
    g_otaBadge = lv_button_create(g_scr);
    lv_obj_set_height(g_otaBadge, S(30));
    lv_obj_set_style_radius(g_otaBadge, S(15), 0);
    lv_obj_set_style_shadow_width(g_otaBadge, 0, 0);
    lv_obj_set_style_pad_hor(g_otaBadge, X(14), 0);
    lv_obj_set_style_pad_ver(g_otaBadge, 0, 0);
    lv_obj_set_style_bg_color(g_otaBadge, lv_color_hex(COL_ACCENT), 0);
    lv_obj_set_pos(g_otaBadge, X(430), Y(7));
    g_otaBadgeLabel = label(g_otaBadge, fonts::ui16, 0x15161A);
    lv_obj_center(g_otaBadgeLabel);
    lv_obj_add_event_cb(g_otaBadge, [](lv_event_t *) { showOnTop(g_otaConfirm); }, LV_EVENT_CLICKED, nullptr);
    lv_obj_set_hidden(g_otaBadge, true);

    g_otaConfirm = fullScreen(LV_OPA_90);
    g_otaConfirmText = label(g_otaConfirm, fonts::ui20, COL_TEXT);
    lv_obj_set_width(g_otaConfirmText, X(620));
    lv_label_set_long_mode(g_otaConfirmText, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_style_text_align(g_otaConfirmText, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(g_otaConfirmText, LV_ALIGN_CENTER, 0, -Y(60));
    lv_obj_t *install = textButton(g_otaConfirm, tr(Str::InstallNow), COL_PRIMARY, [](lv_event_t *) {
        setHidden(g_otaConfirm, true);
        if (live()) ota::requestInstall();
    });
    lv_obj_align(install, LV_ALIGN_CENTER, -X(110), Y(90));
    lv_obj_t *later = textButton(g_otaConfirm, tr(Str::Later), 0x232326, [](lv_event_t *) { setHidden(g_otaConfirm, true); });
    lv_obj_align(later, LV_ALIGN_CENTER, X(110), Y(90));

    g_otaProgress = fullScreen(LV_OPA_COVER);
    g_otaProgressText = label(g_otaProgress, fonts::lyricsOther, COL_TEXT);
    lv_obj_set_width(g_otaProgressText, X(680));
    lv_label_set_long_mode(g_otaProgressText, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_style_text_align(g_otaProgressText, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(g_otaProgressText, LV_ALIGN_CENTER, 0, -Y(50));
    g_otaBar = progressBar(g_otaProgress);
    lv_bar_set_range(g_otaBar, 0, 100);
    lv_obj_set_size(g_otaBar, X(520), S(8));
    lv_obj_align(g_otaBar, LV_ALIGN_CENTER, 0, Y(40));
    g_otaClose = textButton(g_otaProgress, tr(Str::Close), 0x232326, [](lv_event_t *) { setHidden(g_otaProgress, true); });
    lv_obj_align(g_otaClose, LV_ALIGN_CENTER, 0, Y(120));
}

void applyOta() {
    bool available = g_ota.state == ota::State::Available;
    setHidden(g_otaBadge, !available || g_s.portalActive);
    if (available) {
        setText(g_otaBadgeLabel, (String(LV_SYMBOL_DOWNLOAD) + i18n::fmt(Str::OtaBadge, g_ota.latest.c_str())).c_str());
        setText(g_otaConfirmText, i18n::fmt(Str::OtaConfirm, g_ota.latest.c_str(), FW_VERSION).c_str());
    }
    bool busy = g_ota.state == ota::State::Downloading || g_ota.state == ota::State::Installed;
    bool failedNow = g_ota.state == ota::State::Failed && !isHidden(g_otaProgress);
    if (busy) {
        if (!board::staticScreenActive()) {
            // Draw the update screen once, then freeze it in internal RAM: flash writes stall
            // PSRAM and would make the live image jerk (board::staticScreenBegin).
            showOnTop(g_otaProgress);
            setHidden(g_otaClose, true);
            setHidden(g_otaBar, false);
            setText(g_otaProgressText, (g_ota.sent ? String(tr(Str::OtaUpdatingSent))
                                                   : i18n::fmt(Str::OtaUpdating, g_ota.latest.c_str())).c_str());
            lv_bar_set_value(g_otaBar, 0, LV_ANIM_OFF);
            lv_refr_now(nullptr);
            lv_area_t t, b;
            lv_obj_get_coords(g_otaProgressText, &t);
            lv_obj_get_coords(g_otaBar, &b);
            lv_color_t acc = lv_color_hex(COL_ACCENT);
            board::staticScreenBegin(board::StaticScreen{t.y1 - 4, t.y2 + 5, b.x1, b.x2 + 1, b.y1, b.y2 + 1,
                                                         lv_color_to_u16(acc)});
        }
        board::staticScreenProgress(g_ota.percent);
        if (!board::HAS_STATIC_SCREEN) lv_bar_set_value(g_otaBar, g_ota.percent, LV_ANIM_OFF);   // live screen
    } else if (failedNow) {
        board::staticScreenEnd();
        setHidden(g_otaBar, true);
        setHidden(g_otaClose, false);
        setText(g_otaProgressText, i18n::fmt(Str::OtaFailed, g_ota.error.c_str(), FW_VERSION).c_str());
    }
}

// Five bars on a baseline, each aligned to the bottom so a change of height grows upwards.
void buildEqualizer() {
    const int w = S(5), gap = S(4), h = Y(24);
    g_eq = lv_obj_create(g_scr);
    lv_obj_remove_style_all(g_eq);
    lv_obj_set_size(g_eq, EQ_BARS * w + (EQ_BARS - 1) * gap, h);
    lv_obj_set_scrollable(g_eq, false);
    lv_obj_set_clickable(g_eq, false);
    lv_obj_align(g_eq, LV_ALIGN_TOP_RIGHT, -X(24), Y(10));
    lv_obj_set_hidden(g_eq, true);
    for (int i = 0; i < EQ_BARS; i++) {
        lv_obj_t *b = lv_obj_create(g_eq);
        lv_obj_remove_style_all(b);
        lv_obj_set_style_bg_color(b, lv_color_hex(COL_ACCENT), 0);
        lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
        lv_obj_set_style_radius(b, S(2), 0);
        lv_obj_set_width(b, w);
        lv_obj_set_height(b, h * EQ_REST[i] / 22);
        lv_obj_set_clickable(b, false);
        lv_obj_align(b, LV_ALIGN_BOTTOM_LEFT, i * (w + gap), 0);
        g_eqBar[i] = b;
    }
}

// Stopped when it is not shown: a hidden object still animates, and this panel spends its
// evenings dimmed on the clock view with nothing else moving.
void eqRun(bool on) {
    if (!g_eq || on == g_eqRunning) return;
    g_eqRunning = on;
    const int h = lv_obj_get_height(g_eq);
    for (int i = 0; i < EQ_BARS; i++) {
        lv_anim_delete(g_eqBar[i], nullptr);
        if (!on) {
            lv_obj_set_height(g_eqBar[i], h * EQ_REST[i] / 22);   // back to the logo's own shape
            continue;
        }
        lv_anim_t a;
        lv_anim_init(&a);
        lv_anim_set_var(&a, g_eqBar[i]);
        lv_anim_set_exec_cb(&a, [](void *o, int32_t v) { lv_obj_set_height((lv_obj_t *)o, v); });
        // A third of the height, never less: a bar that shrinks to a dot reads as dirt on the
        // glass, and five dots in a corner say nothing at all.
        lv_anim_set_values(&a, h / 3, h);
        lv_anim_set_duration(&a, EQ_MS[i]);
        lv_anim_set_playback_duration(&a, EQ_MS[i] * 3 / 4);
        lv_anim_set_delay(&a, i * 80);
        lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
        lv_anim_set_path_cb(&a, lv_anim_path_ease_in_out);
        lv_anim_start(&a);
    }
}

void build() {
    // LVGL's theme colours (slider tracks, switches, dropdowns, message boxes): the brand green,
    // not the default blue.
    lv_display_t *disp = lv_display_get_default();
    lv_display_set_theme(disp, lv_theme_default_init(disp, lv_color_hex(COL_ACCENT), lv_color_hex(COL_PRIMARY), false,
                                                     fonts::ui20));   // LV_FONT_DEFAULT has no letters
    g_scr = lv_obj_create(nullptr);
    lv_obj_set_style_bg_color(g_scr, lv_color_hex(COL_BG), 0);
    lv_obj_set_style_text_color(g_scr, lv_color_hex(COL_TEXT), 0);
    lv_obj_set_scrollable(g_scr, false);

    g_bg = lv_image_create(g_scr);
    lv_obj_set_pos(g_bg, 0, 0);
    lv_obj_set_size(g_bg, SCREEN_W, SCREEN_H);
    lv_obj_set_clickable(g_bg, false);
    lv_obj_set_hidden(g_bg, true);

    // The TextFromTrack mark before the zone name, like the companion's desktop UI.
    lv_obj_t *mark = lv_image_create(g_scr);
    lv_image_set_src(mark, &tft_icon);
    lv_obj_set_pos(mark, X(24), Y(11));
    lv_obj_set_clickable(mark, false);
    g_zone = label(g_scr, fonts::ui16, COL_MID);
    lv_obj_set_pos(g_zone, X(24) + tft_icon.header.w + S(8), Y(12));
    // A source chosen by hand (server, companion) does not follow the hi-fi: when the zone's box
    // plays something else (Spotify, AirPlay), a note in the accent colour sits right of the zone's
    // name, and a tap offers Automatic. An icon, not a sentence: it stays as long as that lasts.
    g_boxBadge = lv_button_create(g_scr);
    lv_obj_set_size(g_boxBadge, S(26), S(26));
    lv_obj_set_style_radius(g_boxBadge, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_shadow_width(g_boxBadge, 0, 0);
    lv_obj_set_style_pad_all(g_boxBadge, 0, 0);
    lv_obj_set_style_bg_color(g_boxBadge, lv_color_hex(COL_ACCENT), 0);
    lv_obj_set_ext_click_area(g_boxBadge, S(14));
    lv_obj_t *note = label(g_boxBadge, fonts::ui16, 0x15161A);
    lv_label_set_text(note, LV_SYMBOL_AUDIO);
    lv_obj_center(note);
    lv_obj_add_event_cb(g_boxBadge, [](lv_event_t *) {
        if (!g_s.boxElsewhere.length()) return;
        settingsui::askSource(settings::SourceKind::Auto,
                              i18n::fmt(Str::BoxElsewhereTitle, g_s.boxElsewhere.c_str()).c_str());
    }, LV_EVENT_CLICKED, nullptr);
    lv_obj_set_hidden(g_boxBadge, true);
    buildSleepButton();
    g_status = label(g_scr, fonts::ui16, COL_DIM);
    lv_obj_set_width(g_status, X(460));
    lv_obj_set_style_text_align(g_status, LV_TEXT_ALIGN_RIGHT, 0);
    marquee(g_status);
    lv_obj_align(g_status, LV_ALIGN_TOP_RIGHT, -X(24), Y(12));
    // Built here, before the clock overlay, so it dims with the rest of the header instead of
    // floating above it.
    buildEqualizer();

    auto viewBox = []() {
        lv_obj_t *v = lv_obj_create(g_scr);
        lv_obj_remove_style_all(v);
        lv_obj_set_size(v, SCREEN_W, SCREEN_H);
        lv_obj_set_scrollable(v, false);
        lv_obj_set_clickable(v, false);   // taps and swipes reach the screen
        return v;
    };
    g_lyricsView = viewBox();

    g_thumb = lv_image_create(g_lyricsView);
    lv_obj_set_pos(g_thumb, TRACK_X, Y(37));
    lv_obj_set_size(g_thumb, net::COVER_THUMB_PX, net::COVER_THUMB_PX);
    lv_image_set_inner_align(g_thumb, LV_IMAGE_ALIGN_CENTER);
    lv_obj_set_clickable(g_thumb, false);
    lv_obj_set_hidden(g_thumb, true);

    g_title = label(g_lyricsView, fonts::ui20, COL_TEXT);
    lv_obj_set_width(g_title, TRACK_W);
    marquee(g_title);
    lv_obj_set_pos(g_title, TRACK_X, Y(40));
    g_artist = label(g_lyricsView, fonts::ui16, COL_MID);
    lv_obj_set_width(g_artist, TRACK_W);
    marquee(g_artist);
    lv_obj_set_pos(g_artist, TRACK_X, Y(68));

    g_stage = lv_obj_create(g_lyricsView);
    lv_obj_remove_style_all(g_stage);
    lv_obj_set_size(g_stage, SCREEN_W - 2 * X(20), Y(340));
    lv_obj_set_pos(g_stage, X(20), Y(98));
    lv_obj_set_scrollable(g_stage, false);
    g_rowsBox = lv_obj_create(g_stage);
    lv_obj_remove_style_all(g_rowsBox);
    lv_obj_set_size(g_rowsBox, lv_pct(100), lv_pct(100));
    lv_obj_set_scrollable(g_rowsBox, false);
    lv_obj_set_clickable(g_rowsBox, false);
    lv_obj_set_flex_flow(g_rowsBox, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(g_rowsBox, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(g_rowsBox, Y(10), 0);
    // Fixed budget so the stage never overflows: neighbours on one line, the current line on
    // at most two; longer text ends with "…". 4 x 41 + 2 x 60 + gaps fits the 340 px stage.
    for (int i = 0; i < LYRIC_ROWS; i++) {
        bool cur = i == CURRENT_ROW;
        const lv_font_t *font = cur ? fonts::lyricsCurrent : fonts::lyricsOther;
        lv_obj_t *l = label(g_rowsBox, font, cur ? COL_TEXT : COL_DIM);
        int32_t lh = lv_font_get_line_height(font);
        lv_obj_set_width(l, SCREEN_W - 2 * X(20));
        lv_obj_set_height(l, LV_SIZE_CONTENT);
        lv_obj_set_style_max_height(l, cur ? 2 * lh : lh, 0);
        lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
        g_rows[i] = l;
    }

    g_message = label(g_lyricsView, fonts::lyricsOther, COL_MID);
    lv_obj_set_width(g_message, X(700));
    lv_label_set_long_mode(g_message, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_style_text_align(g_message, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(g_message, LV_ALIGN_CENTER, 0, Y(10));

    g_bar = lv_bar_create(g_lyricsView);
    lv_obj_set_size(g_bar, X(640), S(4));
    lv_obj_align(g_bar, LV_ALIGN_BOTTOM_MID, 0, -Y(20));
    lv_bar_set_range(g_bar, 0, 1000);
    lv_obj_set_style_bg_color(g_bar, lv_color_hex(0x2E2E32), LV_PART_MAIN);
    lv_obj_set_style_bg_color(g_bar, lv_color_hex(COL_ACCENT), LV_PART_INDICATOR);
    makeSeekable(g_bar);
    g_elapsed = label(g_lyricsView, fonts::ui16, COL_DIM);
    lv_obj_align(g_elapsed, LV_ALIGN_BOTTOM_LEFT, X(24), -Y(10));
    g_total = label(g_lyricsView, fonts::ui16, COL_DIM);
    lv_obj_align(g_total, LV_ALIGN_BOTTOM_RIGHT, -X(24), -Y(10));

    g_coverView = viewBox();
    buildCoverView();
    buildPageDots();

    buildSetup();
    buildControls();
    settingsui::build(g_scr, settingsui::Hooks{
        [](int percent) {   // live preview while the slider moves (the screen is awake)
            lv_anim_delete(&g_backlight, backlightExec);
            g_backlight = percent;
            board::setBacklight((uint8_t)percent);
        },
        []() { onZone(nullptr); },
        []() { showOnTop(g_otaConfirm); },
        []() { wifiui::open(); },
        []() { openSleepPage(); },
        []() { openWakePage(); },
    });
    if (board::HAS_LIBRARY) libui::build(g_scr);
    if (board::HAS_QUEUE) queueui::build(g_scr);
    wifiui::build(g_scr);
    buildVolumePopup();
    buildOffsetPopup();
    buildSleepPage();
    buildWakePage();
    buildRingPopup();
#if BOARD_HAS_GROUPING
    buildZoneSheet();
#endif
    buildMusicEdit();
    buildClock();
    buildCodePopup();
    buildOta();
    for (lv_obj_t *o : {g_stage, g_setup}) lv_obj_set_clickable(o, false);
    lv_obj_add_event_cb(g_scr, onScreenTap, LV_EVENT_CLICKED, nullptr);
    lv_obj_add_event_cb(g_scr, onGesture, LV_EVENT_GESTURE, nullptr);
    lv_obj_add_event_cb(g_scr, onLongPress, LV_EVENT_LONG_PRESSED, nullptr);
    showView(settings::view() >= 2 ? View::Clock : settings::view() == 1 ? View::Cover : View::Lyrics);
}

void setRows(int index) {
    const lyrics::Lyrics *l = g_s.lyrics.get();
    for (int r = 0; r < LYRIC_ROWS; r++) {
        int i = index - CURRENT_ROW + r;
        const char *text = "";
        if (l && i >= 0 && i < (int)l->lines.size()) text = l->lines[i].text.c_str();
        // Before the first line, show the first lines dimmed below an empty current row.
        setText(g_rows[r], text);
        if (r == CURRENT_ROW) setFitText(g_cvLyric, text);
    }
}

void showMessage(const String &msg, uint32_t colour) {
    setHidden(g_stage, true);
    setHidden(g_message, false);
    setTextColour(g_message, colour);
    setText(g_message, msg.c_str());
}

// Swaps an image's source; the old buffer is freed with the last shared_ptr, so LVGL
// must not keep a cached reference to it.
void swapPicture(lv_obj_t *img, std::shared_ptr<const Picture> &shown, const std::shared_ptr<const Picture> &next) {
    if (shown == next) return;
    std::shared_ptr<const Picture> old = shown;
    shown = next;
    if (shown) {
        lv_image_set_src(img, &shown->dsc);
        setHidden(img, false);
    } else {
        setHidden(img, true);
        lv_image_set_src(img, nullptr);
    }
    if (old) lv_image_cache_drop(&old->dsc);
}

void placeTrackText(bool withThumb) {
    int x = withThumb ? TRACK_X + net::COVER_THUMB_PX + THUMB_GAP : TRACK_X;
    if (lv_obj_get_x(g_title) == x) return;
    int w = TRACK_W - (x - TRACK_X);
    lv_obj_set_pos(g_title, x, Y(40));
    lv_obj_set_width(g_title, w);
    lv_obj_set_pos(g_artist, x, Y(68));
    lv_obj_set_width(g_artist, w);
}

void applyCover(bool track) {
    if (g_s.coverSerial != g_seenCoverSerial) {
        g_seenCoverSerial = g_s.coverSerial;
        swapPicture(g_bg, g_shownBackdrop, g_s.backdrop);
        swapPicture(g_thumb, g_shownThumb, g_s.thumb);
        swapPicture(g_bigCover, g_shownBig, g_s.bigCover);
    }
    bool thumb = track && g_shownThumb;
    setHidden(g_thumb, !thumb);
    placeTrackText(thumb);
}

// The queue button adds one control to the bar: each a little narrower, so the gaps stay as they
// were. Follows the source in use, which an automatic choice only knows after a while.
void fitQueueButton() {
#if BOARD_HAS_QUEUE
    if (isHidden(g_btnQueue) != g_s.canQueueAndGroup) return;
    bool more = g_s.canQueueAndGroup;
    setHidden(g_btnQueue, !more);
    for (uint32_t i = 0; i < lv_obj_get_child_count(g_controls); i++) {
        lv_obj_t *c = lv_obj_get_child(g_controls, i);
        if (c != g_btnZone && c != g_volLabel) lv_obj_set_size(c, S(more ? 70 : 76), S(more ? 70 : 76));
    }
    lv_obj_set_width(g_btnZone, X(more ? 130 : 150));
    lv_obj_set_width(g_zoneBtnLabel, X(more ? 104 : 124));
    lv_obj_set_width(g_volLabel, X(more ? 70 : 80));
#endif
}

void applySnapshot() {
    fitQueueButton();
    // Setup overlay
    bool setup = g_s.portalActive;
    if (setup) applyCover(false);
    setHidden(g_setup, !setup);
    if (setup) {
        String wifi = "WIFI:T:WPA;S:" + qrEscape(g_s.apSsid) + ";P:" + qrEscape(g_s.apPass) + ";;";
        String url = "http://" + g_s.apIp + "/";
        if (wifi != g_qrWifiData) {
            g_qrWifiData = wifi;
            lv_qrcode_update(g_qrWifi, wifi.c_str(), wifi.length());
        }
        if (url != g_qrUrlData) {
            g_qrUrlData = url;
            lv_qrcode_update(g_qrUrl, url.c_str(), url.length());
        }
        String t = i18n::fmt(Str::SetupByHand, g_s.apSsid.c_str(), g_s.apPass.c_str(), url.c_str());
        if (g_s.phase == net::Phase::WifiFailed) t += "\n\n" + g_s.status;
        setText(g_setupText, t.c_str());
        return;
    }

    setText(g_zone, g_s.zoneName.length() ? (g_s.zoneName + (g_s.zonePinned ? "" : "  (auto)")).c_str() : "");
    bool box = g_s.boxElsewhere.length() && g_s.zoneName.length() && !g_s.portalActive;
    setHidden(g_boxBadge, !box);
    if (box) {
        lv_obj_update_layout(g_zone);
        lv_obj_align_to(g_boxBadge, g_zone, LV_ALIGN_OUT_RIGHT_MID, S(10), 0);
    }
    bool bad = g_s.phase == net::Phase::WifiFailed || g_s.phase == net::Phase::CompanionError;
    g_errorShown = g_s.commandError.length() && millis() - g_s.commandErrorAt < COMMAND_ERROR_MS;
    setTextColour(g_status, bad || g_errorShown ? COL_ERROR : COL_DIM);
    if (g_s.pairingHint.length() && !g_hintStarted) {
        g_hintStarted = true;
        g_hintSince = millis();
    }
    g_hintShown = g_s.pairingHint.length() && millis() - g_hintSince < PAIRING_HINT_MS && !bad && !g_errorShown;
    for (lv_obj_t *dot : g_pageDots) setHidden(dot, g_hintShown);   // the hint scrolls across them
    // The bars say "playing" better than the word did, and only that: every other state - paused,
    // an error, a zone with nothing in it - still has words, which the bars would not carry.
    bool eqOn = g_s.phase == net::Phase::Playing && g_s.playing() && !bad && !g_errorShown && !g_hintShown;
    setHidden(g_eq, !eqOn);
    eqRun(eqOn);
    setText(g_status, g_errorShown  ? g_s.commandError.c_str()
                      : g_hintShown ? g_s.pairingHint.c_str()
                      : eqOn        ? ""
                                    : g_s.status.c_str());
    syncSleepTimer();
    syncRing();
    updateControls();

    bool track = g_s.phase == net::Phase::Playing || (g_s.title.length() && bad);
    applyCover(track);
    setText(g_title, track ? g_s.title.c_str() : "");
    setText(g_artist, track ? (g_s.artist + (g_s.album.length() ? "  -  " + g_s.album : "")).c_str() : "");
    setFitText(g_cvTitle, track ? g_s.title.c_str() : "");
    setFitText(g_cvArtist, track ? g_s.artist.c_str() : "");
    setFitText(g_cvAlbum, track ? g_s.album.c_str() : "");
    if (g_s.lyricsStatus != net::LyricsStatus::Found) setFitText(g_cvLyric, "");
    applyView();
    setHidden(g_bar, !track);
    setHidden(g_elapsed, !track);
    setHidden(g_total, !track);

    if (!track) {
        // The same sentence twice, large in the middle and small in the corner, is how the very
        // first start looks to someone waiting for something to happen. The middle is the one
        // that reads, so the corner steps back while it is showing.
        showMessage(g_s.status, bad ? COL_ERROR : COL_MID);
        setText(g_status, "");
        return;
    }
    switch (g_s.lyricsStatus) {
        case net::LyricsStatus::Found:
            setHidden(g_message, true);
            setHidden(g_stage, false);
            if (g_s.lyricsSerial != g_seenLyricsSerial) {
                g_seenLyricsSerial = g_s.lyricsSerial;
                g_shownIndex = INT32_MIN;   // force a redraw of the rows
            }
            break;
        case net::LyricsStatus::Loading: showMessage(tr(Str::LyricsLooking), COL_DIM); break;
        case net::LyricsStatus::Instrumental: showMessage(tr(Str::Instrumental), COL_MID); break;
        case net::LyricsStatus::NotFound: showMessage(tr(Str::LyricsNotFound), COL_DIM); break;
        case net::LyricsStatus::Error: showMessage(i18n::fmt(Str::LyricsUnavailable, g_s.lyricsError.c_str()), COL_ERROR); break;
        case net::LyricsStatus::None: showMessage(g_s.lyricsError, COL_DIM); break;
    }
}

int32_t rowCentre(lv_obj_t *row) { return lv_obj_get_y(row) + lv_obj_get_height(row) / 2; }

void scrollExec(void *obj, int32_t v) {
    lv_obj_set_style_translate_y((lv_obj_t *)obj, v, 0);
    // The incoming last line fades in as it slides into the clipped stage.
    lv_opa_t opa = g_scrollFrom > 0 ? (lv_opa_t)(255 - 255 * v / g_scrollFrom) : LV_OPA_COVER;
    lv_obj_set_style_opa(g_rows[LYRIC_ROWS - 1], opa, 0);
    g_scrollFrames++;
}

// Profiling of the slides: frames, refresh time (render + flush), flush time.
uint32_t g_refrUs = 0, g_refrCount = 0, g_flushCount0 = 0, g_flushUs0 = 0;
int64_t g_refrStart = 0;

void onRefr(lv_event_t *e) {
    if (lv_event_get_code(e) == LV_EVENT_REFR_START) g_refrStart = esp_timer_get_time();
    else if (g_refrStart) {
        g_refrUs += (uint32_t)(esp_timer_get_time() - g_refrStart);
        g_refrCount++;
    }
}

void scrollDone(lv_anim_t *) {
    static uint8_t logged = 0;
    if (logged >= 3) return;   // a few samples per boot, for tuning
    logged++;
    uint32_t ms = millis() - g_scrollStartedAt, fc, fus;
    board::flushStats(fc, fus);
    Serial.printf("[ui] scroll: %u steps in %u ms, %u refreshes %u ms, %u flushes %u ms\n", (unsigned)g_scrollFrames,
                  (unsigned)ms, (unsigned)g_refrCount, (unsigned)(g_refrUs / 1000), (unsigned)(fc - g_flushCount0),
                  (unsigned)((fus - g_flushUs0) / 1000));
}

void tickLyrics(uint32_t now) {
    if (g_s.portalActive || g_s.lyricsStatus != net::LyricsStatus::Found || !g_s.lyrics) return;
    const lyrics::Lyrics &l = *g_s.lyrics;
    int32_t pos = g_s.positionAt(now);
    int index;
    if (l.synced) {
        index = lyrics::currentIndex(l, pos + settings::leadMs() - effectiveOffset());
    } else {
        // Plain lyrics: no timing, so scroll in proportion to the track position.
        index = g_s.durationMs ? (int)((int64_t)pos * (int64_t)l.lines.size() / g_s.durationMs) : 0;
        if (index >= (int)l.lines.size()) index = l.lines.size() - 1;
    }
    if (index == g_shownIndex) return;
    // One line forward: slide. A seek, a new track or going back: jump.
    bool slide = settings::scroll() && g_shownIndex != INT32_MIN && index == g_shownIndex + 1;
    int32_t before = 0;
    if (slide) {
        lv_obj_update_layout(g_stage);
        before = rowCentre(g_rows[CURRENT_ROW + 1]);   // where the new current line is now
    }
    g_shownIndex = index;
    setRows(index);
    if (!slide) {
        lv_anim_delete(g_rowsBox, scrollExec);
        if (lv_obj_get_style_translate_y(g_rowsBox, LV_PART_MAIN) != 0) scrollExec(g_rowsBox, 0);
        return;
    }
    lv_obj_update_layout(g_stage);
    int32_t from = before - rowCentre(g_rows[CURRENT_ROW]) + lv_obj_get_style_translate_y(g_rowsBox, LV_PART_MAIN);
    lv_anim_delete(g_rowsBox, scrollExec);
    if (from <= 0) {
        scrollExec(g_rowsBox, 0);
        return;
    }
    if (g_demo && g_demoManualSlide) {   // frames for the showcase animation: see demoSlide()
        g_scrollFrom = from;
        scrollExec(g_rowsBox, from);
        return;
    }
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, g_rowsBox);
    lv_anim_set_exec_cb(&a, scrollExec);
    lv_anim_set_values(&a, from, 0);
    lv_anim_set_duration(&a, SCROLL_MS);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
    lv_anim_set_completed_cb(&a, scrollDone);
    g_scrollFrom = from;
    scrollExec(g_rowsBox, from);
    g_scrollFrames = 0;
    g_scrollStartedAt = millis();
    g_refrUs = g_refrCount = 0;
    board::flushStats(g_flushCount0, g_flushUs0);
    lv_anim_start(&a);
}

void tickProgress(uint32_t now) {
    if (g_s.portalActive || !g_s.durationMs || now - g_lastProgress < 250) return;
    if (seekHolding(now)) return;   // the finger's target wins
    g_lastProgress = now;
    int32_t pos = g_s.positionAt(now);
    // Only the visible view: hidden widgets would still cost a redraw when shown again anyway.
    bool cover = g_view == View::Cover;
    lv_bar_set_value(cover ? g_cvBar : g_bar, (int32_t)((int64_t)pos * 1000 / g_s.durationMs), LV_ANIM_OFF);
    char a[12], b[12];
    fmtTime(a, sizeof a, pos);
    fmtTime(b, sizeof b, g_s.durationMs);
    setText(cover ? g_cvElapsed : g_elapsed, a);
    setText(cover ? g_cvTotal : g_total, b);
}

void backlightExec(void *, int32_t v) {
    g_backlight = v;
    board::setBacklight((uint8_t)v);
}

void fadeBacklight(int32_t to, uint32_t ms) {
    lv_anim_delete(&g_backlight, backlightExec);
    if (g_backlight == to) return;
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, &g_backlight);
    lv_anim_set_exec_cb(&a, backlightExec);
    lv_anim_set_values(&a, g_backlight, to);
    lv_anim_set_duration(&a, ms);
    lv_anim_set_completed_cb(&a, [](lv_anim_t *) { Serial.printf("[ui] backlight %d %%\n", (int)g_backlight); });
    lv_anim_start(&a);
}

// Every touch keeps the screen awake. The one that lands on a dark screen only wakes it:
// the indev sees the event before any object, and stops it there until the release.
void onIndevEvent(lv_event_t *e) {
    lv_event_code_t code = lv_event_get_code(e);
    g_activeAt = millis();
    g_touchAt = g_activeAt;
    if (code == LV_EVENT_PRESSED && g_screen == Screen::Off) g_swallowTouch = true;
    if (g_swallowTouch) {
        lv_indev_stop_processing(lv_indev_active());
        if (code == LV_EVENT_RELEASED) g_swallowTouch = false;
    }
}

void hookTouch() {
    if (g_hookedIndev) return;
    lv_indev_t *indev = lv_indev_get_next(nullptr);   // touch may come up late (console touchdiag)
    if (!indev) return;
    g_hookedIndev = indev;
    for (lv_event_code_t c : {LV_EVENT_PRESSED, LV_EVENT_RELEASED, LV_EVENT_CLICKED, LV_EVENT_SHORT_CLICKED,
                              LV_EVENT_LONG_PRESSED, LV_EVENT_LONG_PRESSED_REPEAT})
        lv_indev_add_event_cb(indev, onIndevEvent, c, nullptr);
}

// The clock face's text: the time, the date, the weather and the headlines. Called once a
// minute while it is on screen, and whenever something it shows has changed.
void fillClock(bool force) {
    time_t t = time(nullptr);
    struct tm lt;
    localtime_r(&t, &lt);
    if (lt.tm_year + 1900 < 2025) return;   // SNTP has not answered yet
    if (!force && !g_newsDirty && lt.tm_min == g_clockMinute &&
        g_s.weatherSerial == g_clockWeatherSerial && g_s.newsSerial == g_clockNewsSerial)
        return;
    g_clockMinute = lt.tm_min;
    g_clockWeatherSerial = g_s.weatherSerial;
    if (g_newsDirty || g_s.newsSerial != g_clockNewsSerial) {
        g_newsDirty = false;
        g_clockNewsSerial = g_s.newsSerial;
        startNews(g_s.news.c_str());
    }

    if (g_s.weather.valid) {
        String w = g_s.weather.place + "   " + String((int)g_s.weather.tempC) + " \u00B0C";
        const char *what = net::weather::describe(g_s.weather.code);
        if (*what) w += String("   ") + what;
        w += "   " + i18n::fmt(Str::WeatherRange, (int)g_s.weather.minC, (int)g_s.weather.maxC);
        setText(g_clockWeather, w.c_str());
    } else {
        setText(g_clockWeather, "");
    }
    char buf[48];
    strftime(buf, sizeof buf, "%H:%M", &lt);
    setText(g_clockTime, buf);
    String date = clockDate(lt.tm_wday, lt.tm_mday, lt.tm_mon);
    String soon = wakeSoon(lt);
    if (soon.length()) date += i18n::fmt(Str::ClockWake, soon.c_str());
    setText(g_clockDate, date.c_str());
    String track = g_s.title.length() ? (g_s.state == "paused" ? tr(Str::ClockPaused) : "") + g_s.title +
                                            (g_s.artist.length() ? "  -  " + g_s.artist : "")
                                      : String();
    setText(g_clockTrack, track.c_str());
}

void tickClock() {
    if (g_clockForced) return;
    bool show = clockWanted();
    setHidden(g_clock, !show);
    if (!show) {
        g_clockMinute = -1;
        return;
    }
    fillClock(false);
}

// Every menu and popup a user may walk away from. Not the update's progress, the wake-up's ring
// or the code a browser is waiting for: those close themselves when they are done.
void closeMenus() {
    closePicker();
    settingsui::close();
    wifiui::close();
    if (board::HAS_LIBRARY) libui::close();
    if (board::HAS_QUEUE) queueui::close();
    for (lv_obj_t *o : {g_volPopup, g_offPopup, g_slpPopup, g_wakePopup, g_musicEdit, g_otaConfirm}) setHidden(o, true);
    showControls(false);
}

// What must keep the screen awake while it shows: an update running, the wake-up ringing, a code
// the settings page is waiting for.
bool heldOpen() { return !isHidden(g_otaProgress) || !isHidden(g_ringPopup) || !isHidden(g_codePopup); }

void tickSleep(uint32_t now) {
    hookTouch();
    // A menu left open no longer keeps the screen on: it closes after MENU_IDLE_MS without a touch
    // (counted from its opening when that came from the console, not from a finger).
    static uint32_t menuOpenAt = 0;
    bool open = overlayOpen();
    if (!open || heldOpen()) menuOpenAt = 0;   // the count starts again once those are gone
    else if (!menuOpenAt) menuOpenAt = now ? now : 1;
    uint32_t lastHand = (int32_t)(g_touchAt - menuOpenAt) > 0 ? g_touchAt : menuOpenAt;
    if (open && !g_demo && !g_s.portalActive && !heldOpen() && now - lastHand >= MENU_IDLE_MS) {
        Serial.println("[ui] menu left open: closed");
        closeMenus();
        applyView();
    }
    bool busy = g_demo || g_s.portalActive || g_s.playing() || g_swallowTouch || heldOpen();
    if (busy) g_activeAt = now;
    // The sleep timer paused the zone: the screen goes off with the music (with a touch to wake
    // it; without one it could not come back but by playback, so it only dims as usual). A touch,
    // or the music playing again a few seconds on, gives the usual rules back.
    if (g_s.sleepPausing && !g_sawSleepPausing && !g_demo) {
        g_sleepOffAt = now ? now : 1;
        Serial.println("[ui] sleep timer: the screen goes off with the music");
    }
    g_sawSleepPausing = g_s.sleepPausing;
    if (g_sleepOffAt && ((int32_t)(g_touchAt - g_sleepOffAt) > 0 || (g_s.playing() && now - g_sleepOffAt > 5000)))
        g_sleepOffAt = 0;
    uint32_t idle = now - g_activeAt;
    uint32_t offAfter = (uint32_t)settings::sleepMin() * 60000u;
    Screen want = Screen::On;
    if (idle >= DIM_AFTER_MS) want = Screen::Dimmed;
    // Without touch nothing could wake it but playback: dim only.
    if (offAfter && idle >= offAfter && g_hookedIndev) want = Screen::Off;
    if (g_sleepOffAt && g_hookedIndev) want = Screen::Off;
    // "No light": falling asleep with the music, the screen goes black 10 s after the last touch
    // while the timer runs, and then only a touch lights it: not the timer's end, not a `timer
    // off`, not the music starting again - nobody wants to be woken by the screen. After a touch,
    // 10 s on, it goes black again if the timer still runs.
    if (!g_darkAt && settings::timerDark() && g_s.sleepSet && !g_demo && g_hookedIndev &&
        now - g_touchAt >= SLEEP_DARK_MS) {
        g_darkAt = now ? now : 1;
        Serial.println("[ui] no light: the screen stays black until a touch");
    }
    if (g_darkAt && ((int32_t)(g_touchAt - g_darkAt) > 0 || g_demo || !g_hookedIndev)) g_darkAt = 0;
    if (g_darkAt) want = Screen::Off;
    // The sunrise: over the 10 min before the wake-up the screen comes out of the night (a black
    // "no light" screen too: this light is the one asked for), warm, from 1 % to the awake level,
    // on the idle clock.
    static float sun = -1;
    static uint32_t lastSun = 0;
    if (now - lastSun >= 1000) {
        lastSun = now;
        time_t t = time(nullptr);
        struct tm lt;
        localtime_r(&t, &lt);
        sun = g_demo || settings::wakeSkip() || g_s.portalActive
                  ? -1
                  : net::wake::sunrise(net::wake::msToRing(lt, settings::wakeOn(), settings::wakeMinute(), settings::wakeDays()));
        if ((sun >= 0) != g_sunrise) {
            g_sunrise = sun >= 0;
            Serial.printf("[ui] sunrise %s\n", g_sunrise ? "begins: the screen lights up before the wake-up" : "over");
            uint8_t w = settings::warmth();
            board::setWarmth((g_sunrise || g_night) && w < NIGHT_WARMTH ? NIGHT_WARMTH : w);
        }
        if (g_sunrise && g_screen == Screen::Dimmed && !g_s.playing()) {
            int32_t pct = 1 + (int32_t)lroundf((awakeBrightness() - 1) * sun);
            lv_anim_delete(&g_backlight, backlightExec);
            if (pct != g_backlight) backlightExec(&g_backlight, pct);
        }
    }
    if (g_sunrise && !g_s.playing()) {
        g_darkAt = g_sleepOffAt = 0;
        want = Screen::Dimmed;
    }
    if (want == g_screen) return;
    Serial.printf("[ui] screen %s\n", want == Screen::On ? "on" : want == Screen::Dimmed ? "dimmed" : "off");
    if (want == Screen::Off) closeMenus();
    g_screen = want;
    tickClock();   // show / hide the idle clock with the dim, not up to a frame later
    if (g_sunrise && want == Screen::Dimmed) return;   // the sunrise sets the light itself
    fadeBacklight(want == Screen::On ? awakeBrightness() : want == Screen::Dimmed ? BRIGHT_DIM : 0,
                  want == Screen::On ? 250 : 1500);
}

}  // namespace

void setView(const String &name) {
    chooseView(name == "clock" ? View::Clock : name == "cover" ? View::Cover : View::Lyrics);
}

const char *viewName() { return g_view == View::Clock ? "clock" : g_view == View::Cover ? "cover" : "lyrics"; }

const char *screenState() {
    return g_screen == Screen::On ? "on" : g_screen == Screen::Dimmed ? "dimmed" : "off";
}

void show() {
    build();
    lv_screen_load(g_scr);
    g_activeAt = millis();
    g_backlight = settings::brightness();
    settingsui::applyTz();
    lv_display_add_event_cb(board::display(), onRefr, LV_EVENT_REFR_START, nullptr);
    lv_display_add_event_cb(board::display(), onRefr, LV_EVENT_REFR_READY, nullptr);
}

void loadShowcase() {
    g_s = showcase::make(g_demoPos);
    g_seenCoverSerial = UINT32_MAX;
    g_shownIndex = INT32_MIN;
    applySnapshot();
    syncVolumePopup();
}

void setDemo(bool on) {
    g_demo = on;
    g_seenVersion = UINT32_MAX;   // live mode redraws everything on the next tick
    g_seenCoverSerial = UINT32_MAX;
    g_shownIndex = INT32_MIN;
    if (on) {
        loadShowcase();
        return;
    }
    showcase("none");
    g_demoManualSlide = false;
    g_seenOtaVersion = UINT32_MAX;   // back to the real update status
}

void demoSeek(int32_t positionMs) {
    if (!g_demo) return;
    g_demoPos = positionMs;
    g_s.positionMs = positionMs;
    g_s.positionAtMs = millis();
}

void demoManualSlide(bool on) { g_demoManualSlide = on; }

void demoSlide(int percent) {
    if (!g_demo || g_scrollFrom <= 0) return;
    float t = percent / 100.0f;
    float eased = 1 - (1 - t) * (1 - t) * (1 - t);   // ease-out, like lv_anim_path_ease_out
    scrollExec(g_rowsBox, (int32_t)lroundf(g_scrollFrom * (1 - eased)));
}

bool showcase(const String &what) {
    if (what == "none") {
        showcase::groupVolume(false);
        showcase::sleepTimer(false);
        showcase::hifiZones(false);
        settingsui::close();
        wifiui::close();
        if (board::HAS_LIBRARY) libui::close();
        if (board::HAS_QUEUE) queueui::close();
        for (lv_obj_t *o : {g_volPopup, g_offPopup, g_slpPopup, g_wakePopup, g_ringPopup, g_musicEdit, g_codePopup, g_otaConfirm, g_otaProgress, g_otaBadge, g_clock})
            setHidden(o, true);
        closePicker();
        // A question box left open (hifi-elsewhere-ask) sits on the top layer, in its backdrop.
        for (int32_t i = (int32_t)lv_obj_get_child_count(lv_layer_top()) - 1; i >= 0; i--) {
            lv_obj_t *c = lv_obj_get_child(lv_layer_top(), i);
            lv_obj_t *box = lv_obj_get_child(c, 0);
            if (box && lv_obj_check_type(box, &lv_msgbox_class)) lv_msgbox_close(box);
        }
        showControls(false);
        g_clockForced = false;
        endSeekDrag();
        // The showcase clock froze the ticker on invented headlines; nothing else would start the
        // real one again until the feed refreshes, a quarter of an hour later. A flag, not a
        // serial: inside the showcase `g_s` is the invented snapshot, so its counters say nothing
        // about the real one that comes back.
        g_newsDirty = true;
        g_ota = ota::Status();
        if (g_demo) loadShowcase();
        return true;
    }
    if (!g_demo) return false;
    if (what == "lyrics" || what == "cover") showView(what == "cover" ? View::Cover : View::Lyrics);
    else if (what == "seek") {   // the bar mid-drag, at 40 % of the track
        showView(View::Lyrics);
        g_seekBar = g_bar;
        showSeekTarget(g_bar, (int32_t)(g_s.durationMs * 2 / 5));
        char total[12];
        fmtTime(total, sizeof total, g_s.durationMs);
        setText(g_total, total);
    } else if (what == "clockview") showView(View::Clock);
    else if (what == "controls") showControls(true);
    else if (what == "settings") {
        settingsui::open();
        ota::Status o;
        o.state = ota::State::UpToDate;
        o.latest = FW_VERSION;
        settingsui::refresh(g_s, o);
    } else if (what == "colours") settingsui::showColourTest();
    else if (what == "sleep" || what == "sleep-page") {   // a timer running: the header's ring, its page
        showcase::sleepTimer(true);
        loadShowcase();
        if (what == "sleep-page") openSleepPage();
    } else if (what == "wake") {
        openWakePage();
    } else if (what == "wake-ring") {
        setHidden(g_ringPopup, false);
    } else if (what == "volume" || what == "volume-group") {
        showcase::groupVolume(what == "volume-group");
        loadShowcase();
        setHidden(g_volPopup, false);
        syncVolumePopup();
    } else if (what == "offset") {
        g_offsetTrack = trackKey();
        g_offsetLocal = 250;
        g_offsetChangedAt = millis() + 3600000;   // keep "0.25 s later" on screen
        showOffset();
        setHidden(g_offPopup, false);
    } else if (what == "zones" || what == "zones-hifi" || what == "zones-actions" || what == "zones-confirm") {
        showcase::hifiZones(what == "zones-hifi");
        loadShowcase();
        onZone(nullptr);
#if BOARD_HAS_GROUPING
        if (what == "zones-actions") openZoneSheet("zone-office");
        if (what == "zones-confirm") {   // a group's question, the menu skipped
            openZoneSheet("zone-kitchen");
            askZone(2);
        }
#endif
    }
    else if (what == "clock" || what == "clock-controls") {   // the face; with its controls bar
        g_clockForced = true;
        setText(g_clockTime, "21:47");
        setText(g_clockDate, clockDate(6, 7, 10).c_str());
        setText(g_clockTrack, (String(tr(Str::ClockPaused)) + "Neon Autumn  -  The Demo Lights").c_str());
        // Invented weather and headlines too: the real ones name the town someone lives in and
        // put a news agency's words in a published picture.
        setText(g_clockWeather, (String("Harbour City   7 \u00B0C   ") + net::weather::describe(0) + "   " +
                                 i18n::fmt(Str::WeatherRange, 4, 11)).c_str());
        startNews("Ferry service returns to the old pier after eleven years   \u00B7   "
                  "City votes to plant four thousand trees along the canal   \u00B7   "
                  "Observatory reopens for the autumn meteor showers");
        // Frozen where it reads, not caught entering from the right: a still picture of a
        // scrolling line should show the line.
        lv_anim_delete(g_clockNews, nullptr);
        lv_obj_set_x(g_clockNews, X(30));
        setHidden(g_clock, false);
        if (what == "clock-controls") showControls(true);
    } else if (what == "update" || what == "confirm") {
        g_ota.state = ota::State::Available;
        g_ota.latest = "v0.2.0";
        applyOta();
        if (what == "confirm") setHidden(g_otaConfirm, false);
    } else if (what == "progress") {
        setHidden(g_otaProgress, false);
        setHidden(g_otaClose, true);
        setHidden(g_otaBar, false);
        setText(g_otaProgressText, i18n::fmt(Str::OtaUpdating, "v0.2.0").c_str());
        lv_bar_set_value(g_otaBar, 42, LV_ANIM_OFF);
    } else if (what == "setup") {
        showcase::fakePortal(g_s);
        applySnapshot();
    } else if (what == "pairing-hint") {
        showView(View::Lyrics);
        g_hintStarted = false;
        showcase::fakePairingHint(g_s);
        applySnapshot();
    } else if (what == "hifi-elsewhere" || what == "hifi-elsewhere-ask") {   // source chosen by hand; the
        showView(View::Lyrics);                                              // zone's box plays something else
        g_s.boxElsewhere = g_s.zoneName;
        applySnapshot();
        if (what == "hifi-elsewhere-ask") lv_obj_send_event(g_boxBadge, LV_EVENT_CLICKED, nullptr);
    } else if (what == "searching" || what == "found-companion" || what == "pairing") {
        showcase::fakeSearching(g_s, what);
        applySnapshot();
    } else if ((what == "library" || what == "library-actions") && board::HAS_LIBRARY) {
        libui::showcase(g_s.thumb, what == "library-actions");
    } else if (what == "queue" && board::HAS_QUEUE) {
        queueui::showcase(g_s.thumb);
    } else if (what == "wifi" || what == "wifi-password") {
        wifiui::showcase(what == "wifi-password");
    } else if (what == "code") {
        setText(g_codeValue, "482913");
        setText(g_codeName, "TFT Panel 7a31");   // invented: a real name carries two MAC bytes
        setHidden(g_codePopup, false);
    } else return false;
    return true;
}

void tick() {
    uint32_t now = millis();
    tickCode();
    tickSleep(now);
    static uint32_t lastClock = 0;
    if (now - lastClock >= 500) {
        lastClock = now;
        tickClock();
    }
    if (g_demo) {   // frozen showcase: no network, the position stays still
        g_s.positionAtMs = now;
        tickLyrics(now);
        tickProgress(now);
        return;
    }
    uint32_t v = net::version();
    if (v != g_seenVersion) {
        g_seenVersion = v;
        g_s = net::snapshot();
        applySnapshot();
        syncVolumePopup();
        if (!isHidden(g_picker)) syncPickerPower();
        wifiui::refresh(g_s);
        if (board::HAS_LIBRARY) libui::refresh(g_s);
        if (board::HAS_QUEUE) queueui::refresh(g_s);
        g_seenOtaVersion = UINT32_MAX;   // badge visibility depends on the portal state
    }
    static uint32_t lastRefresh = 0;
    uint32_t ov = ota::version();
    if (ov != g_seenOtaVersion) {
        g_seenOtaVersion = ov;
        g_ota = ota::status();
        applyOta();
        settingsui::refresh(g_s, g_ota);
    }
    if (now - lastRefresh > 1000) {   // the about row shows live memory
        lastRefresh = now;
        settingsui::refresh(g_s, g_ota);
    }
    tickPopups(now);
    static uint32_t lastSleep = 0;
    if (now - lastSleep >= 1000) {   // the ring and the page count down
        lastSleep = now;
        syncSleepTimer();
        bool night = nightNow() && !g_demo;
        if (night != g_night) {   // evening or morning: the light changes with the hour
            g_night = night;
            Serial.printf("[ui] night screen %s\n", night ? "on: dimmer and warmer" : "off");
            uint8_t w = settings::warmth();
            board::setWarmth(night && w < NIGHT_WARMTH ? NIGHT_WARMTH : w);
            if (g_screen == Screen::On) fadeBacklight(awakeBrightness(), 3000);
        }
    }
    if (board::HAS_LIBRARY) libui::tick(now);
    if (board::HAS_QUEUE) queueui::tick(now);
    if (!isHidden(g_controls) && isHidden(g_picker) && now - g_controlsShownAt > CONTROLS_HIDE_MS)
        showControls(false);
    if (g_errorShown && now - g_s.commandErrorAt >= COMMAND_ERROR_MS) applySnapshot();
    if (g_hintShown && now - g_hintSince >= PAIRING_HINT_MS) applySnapshot();
    tickLyrics(now);
    tickProgress(now);
}

void openLibrary(bool on) {
    if (!board::HAS_LIBRARY) return;
    if (on) libui::open();
    else libui::close();
}

// Same as tapping the artist or album line of the cover view. An explicit name tries one that is
// not playing (console only): the ambiguous cases are hard to reach otherwise.
void findPlaying(bool album, const String &name) {
    if (!board::HAS_LIBRARY) return;
    String who = name.length() ? name : (album ? g_s.album : g_s.artist);
    if (!who.length()) {
        Serial.printf("[lib] no %s playing\n", album ? "album" : "artist");
        return;
    }
    libui::openFind(album, who, g_s.artist);
}

}  // namespace ui
