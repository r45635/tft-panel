#include "settings_screen.h"

#include "../net/lyrics_device.h"
#include "../net/lyrics_source.h"

#include "../layout.h"

#include <Arduino.h>
#include <esp_heap_caps.h>

#include "../net/settings.h"
#include "../net/wake_alarm.h"
#include "../board/board.h"
#include "../board/board_pins.h"
#include "../version.h"
#include "fonts.h"
#include "i18n.h"

namespace settingsui {
namespace {

using layout::S;
using layout::SCREEN_H;
using layout::SCREEN_W;
using layout::X;
using layout::Y;

constexpr uint32_t COL_BG = 0x0B0B0C, COL_ROW = 0x18181B, COL_BTN = 0x232326;
constexpr uint32_t COL_TEXT = 0xF2F2F2, COL_MID = 0xAEAEB2, COL_DIM = 0x78787C, COL_ACCENT = 0x6DB56D;

// In the order of their names in tr(Str::TzNames), one per line.
const char *const TZ_CHOICES[] = {
    "EST5EDT,M3.2.0,M11.1.0", "CST6CDT,M3.2.0,M11.1.0",   "MST7MDT,M3.2.0,M11.1.0",
    "MST7",                   "PST8PDT,M3.2.0,M11.1.0",   "GMT0BST,M3.5.0/1,M10.5.0",
    "CET-1CEST,M3.5.0,M10.5.0/3", "EET-2EEST,M3.5.0/3,M10.5.0/4", "JST-9",
    "AEST-10AEDT,M10.1.0,M4.1.0/3", "UTC0",
};
constexpr int TZ_COUNT = sizeof TZ_CHOICES / sizeof TZ_CHOICES[0];
const int SLEEP_CHOICES[] = {0, 5, 10, 30, 60};   // minutes, 0 = never
const int8_t NIGHT_CHOICES[] = {-1, 21, 22, 23, 0};   // the night screen's first hour, -1 = off

Hooks g_hooks{};
lv_obj_t *g_root = nullptr, *g_list = nullptr;
lv_obj_t *g_leadValue = nullptr, *g_wifiTitle = nullptr, *g_fwTitle = nullptr, *g_fwStatus = nullptr;
lv_obj_t *g_fwButton = nullptr, *g_fwButtonLabel = nullptr, *g_about = nullptr;
lv_obj_t *g_brightness = nullptr, *g_warmth = nullptr, *g_sleep = nullptr, *g_tz = nullptr, *g_night = nullptr;
lv_obj_t *g_swBackdrop = nullptr, *g_swScroll = nullptr, *g_swClock = nullptr, *g_swHifiInputs = nullptr;
lv_obj_t *g_timerSub = nullptr, *g_wakeSub = nullptr;
bool g_updateAvailable = false;
lv_obj_t *g_colourTest = nullptr, *g_ctSlider = nullptr, *g_ctValue = nullptr;

lv_obj_t *patch(lv_obj_t *parent, int x, int y, int w, int h, uint32_t colour, const char *name);
void buildColourTest();

lv_obj_t *label(lv_obj_t *parent, const lv_font_t *font, uint32_t colour, const char *text = "") {
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(colour), 0);
    lv_label_set_text(l, text);
    return l;
}

void setText(lv_obj_t *l, const String &t) {
    const char *cur = lv_label_get_text(l);
    if (!cur || strcmp(cur, t.c_str()) != 0) lv_label_set_text(l, t.c_str());
}

lv_obj_t *button(lv_obj_t *parent, const char *text, lv_event_cb_t cb, lv_obj_t **labelOut = nullptr) {
    lv_obj_t *b = lv_button_create(parent);
    lv_obj_set_style_radius(b, S(22), 0);
    lv_obj_set_style_shadow_width(b, 0, 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(COL_BTN), 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(COL_ACCENT), LV_STATE_PRESSED);
    lv_obj_set_style_pad_hor(b, X(20), 0);
    lv_obj_set_style_pad_ver(b, Y(10), 0);
    lv_obj_t *l = label(b, fonts::ui20, COL_TEXT, text);
    lv_obj_center(l);
    lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, nullptr);
    if (labelOut) *labelOut = l;
    return b;
}

// One settings row: title (and optional subtitle) on the left, `control` area on the right.
lv_obj_t *row(const char *title, lv_obj_t **titleOut = nullptr, lv_obj_t **subtitleOut = nullptr) {
    lv_obj_t *r = lv_obj_create(g_list);
    lv_obj_remove_style_all(r);
    lv_obj_set_size(r, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_style_min_height(r, 64, 0);
    lv_obj_set_style_bg_color(r, lv_color_hex(COL_ROW), 0);
    lv_obj_set_style_bg_opa(r, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(r, S(10), 0);
    lv_obj_set_style_pad_hor(r, X(18), 0);
    lv_obj_set_style_pad_ver(r, Y(8), 0);
    lv_obj_set_style_pad_column(r, X(12), 0);
    lv_obj_set_scrollable(r, false);
    lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(r, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_t *texts = lv_obj_create(r);
    lv_obj_remove_style_all(texts);
    lv_obj_set_size(texts, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_grow(texts, 1);
    lv_obj_set_flex_flow(texts, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scrollable(texts, false);
    lv_obj_t *t = label(texts, fonts::ui20, COL_TEXT, title);
    lv_obj_set_width(t, lv_pct(100));
    lv_label_set_long_mode(t, LV_LABEL_LONG_MODE_DOTS);
    if (titleOut) *titleOut = t;
    if (subtitleOut) {
        lv_obj_t *s = label(texts, fonts::ui16, COL_MID);
        lv_obj_set_width(s, lv_pct(100));
        lv_label_set_long_mode(s, LV_LABEL_LONG_MODE_WRAP);
        *subtitleOut = s;
    }
    return r;
}

lv_obj_t *switchRow(const char *title, bool on, lv_event_cb_t cb) {
    lv_obj_t *r = row(title);
    lv_obj_t *sw = lv_switch_create(r);
    lv_obj_set_size(sw, S(64), S(34));
    lv_obj_set_state(sw, LV_STATE_CHECKED, on);
    lv_obj_set_style_bg_color(sw, lv_color_hex(COL_ACCENT), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_add_event_cb(sw, cb, LV_EVENT_VALUE_CHANGED, nullptr);
    return sw;
}

bool checked(lv_event_t *e) { return lv_obj_has_state((lv_obj_t *)lv_event_get_target(e), LV_STATE_CHECKED); }

lv_obj_t *dropdown(lv_obj_t *parent, const String &options, int selected, lv_event_cb_t cb) {
    lv_obj_t *d = lv_dropdown_create(parent);
    lv_dropdown_set_options(d, options.c_str());
    lv_dropdown_set_selected(d, selected);
    lv_obj_set_width(d, X(300));
    lv_obj_set_style_text_font(d, fonts::ui20, 0);
    lv_obj_set_style_bg_color(d, lv_color_hex(COL_BTN), 0);
    lv_obj_set_style_text_color(d, lv_color_hex(COL_TEXT), 0);
    lv_obj_set_style_border_width(d, 0, 0);
    lv_obj_t *list = lv_dropdown_get_list(d);
    lv_obj_set_style_text_font(list, fonts::ui20, 0);
    lv_obj_set_style_bg_color(list, lv_color_hex(COL_ROW), 0);
    lv_obj_set_style_text_color(list, lv_color_hex(COL_TEXT), 0);
    lv_obj_set_style_max_height(list, 300, 0);
    lv_obj_add_event_cb(d, cb, LV_EVENT_VALUE_CHANGED, nullptr);
    return d;
}

void showLead() {
    char buf[16];
    snprintf(buf, sizeof buf, "%d ms", (int)settings::leadMs());
    setText(g_leadValue, buf);
}

void stepLead(int delta) {
    int v = settings::leadMs() + delta;
    settings::setLead(v < 0 ? 0 : v > 1000 ? 1000 : v);
    showLead();
}

lv_obj_t *g_pageSub = nullptr;

String pageUrl() {
    String ip = net::snapshot().staIp;
    return "http://" + (ip.length() ? ip : net::hostName() + ".local") + "/";
}

void showPageAddress() {
    if (!g_pageSub) return;
    lv_label_set_text(g_pageSub, i18n::fmt(Str::PageAddress, net::displayName().c_str(), pageUrl().c_str()).c_str());
}

// The address QR sits on the top layer, above the code the page then asks for, so it is
// remembered here and closed as soon as that code appears (`closePageQr`).
lv_obj_t *g_pageQr = nullptr;

// Point a phone at it rather than typing an address. Public (console: `settings qr`).
void showPageQrBox() {
    lv_obj_t *mb = lv_msgbox_create(nullptr);
    lv_msgbox_add_title(mb, net::displayName().c_str());
    lv_obj_t *content = lv_msgbox_get_content(mb);
    lv_obj_t *qr = lv_qrcode_create(content);
    lv_qrcode_set_size(qr, S(220));
    lv_qrcode_set_dark_color(qr, lv_color_hex(0x000000));
    lv_qrcode_set_light_color(qr, lv_color_hex(0xFFFFFF));
    String url = pageUrl();
    lv_qrcode_update(qr, url.c_str(), url.length());
    lv_obj_set_style_border_width(qr, S(6), 0);
    lv_obj_set_style_border_color(qr, lv_color_hex(0xFFFFFF), 0);
    lv_msgbox_add_text(mb, url.c_str());
    lv_obj_t *ok = lv_msgbox_add_footer_button(mb, tr(Str::Close));
    lv_obj_set_width(mb, X(520));
    lv_obj_set_style_text_font(mb, fonts::ui20, 0);
    lv_obj_add_event_cb(ok, [](lv_event_t *e) { lv_msgbox_close((lv_obj_t *)lv_event_get_user_data(e)); },
                        LV_EVENT_CLICKED, mb);
    g_pageQr = mb;
    lv_obj_add_event_cb(mb, [](lv_event_t *) { g_pageQr = nullptr; }, LV_EVENT_DELETE, nullptr);
}

// Linking to a TextFromTrack account: a box that follows net::lyricsdevice::link() each second.
lv_obj_t *g_linkBox = nullptr, *g_linkQr = nullptr, *g_linkText = nullptr;
net::lyricsdevice::Link::State g_linkShown = net::lyricsdevice::Link::State::Idle;

void updateLinkBox() {
    if (!g_linkBox) return;
    using St = net::lyricsdevice::Link::State;
    net::lyricsdevice::Link l = net::lyricsdevice::link();
    if (l.state == g_linkShown) return;
    g_linkShown = l.state;
    lv_obj_set_hidden(g_linkQr, l.state != St::Waiting);
    if (l.state == St::Waiting) lv_qrcode_update(g_linkQr, l.url.c_str(), l.url.length());
    String text = l.state == St::Waiting  ? i18n::fmt(Str::LinkScan, l.code.c_str())
                  : l.state == St::Linked ? String(tr(Str::LinkDone))
                  : l.state == St::Failed ? (l.problem.length() ? i18n::fmt(Str::LinkFailed, l.problem.c_str())
                                                                : String(tr(Str::LinkExpired)))
                                          : String(tr(Str::LinkAsking));
    lv_label_set_text(g_linkText, text.c_str());
}

void showLinkBox() {
    net::lyricsdevice::startLink();
    lv_obj_t *mb = lv_msgbox_create(nullptr);
    lv_msgbox_add_title(mb, "TextFromTrack");
    lv_obj_t *content = lv_msgbox_get_content(mb);
    g_linkQr = lv_qrcode_create(content);
    lv_qrcode_set_size(g_linkQr, S(220));
    lv_qrcode_set_dark_color(g_linkQr, lv_color_hex(0x000000));
    lv_qrcode_set_light_color(g_linkQr, lv_color_hex(0xFFFFFF));
    lv_obj_set_style_border_width(g_linkQr, S(6), 0);
    lv_obj_set_style_border_color(g_linkQr, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_hidden(g_linkQr, true);
    g_linkText = lv_label_create(content);
    lv_label_set_long_mode(g_linkText, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(g_linkText, lv_pct(100));
    lv_obj_t *ok = lv_msgbox_add_footer_button(mb, tr(Str::Close));
    lv_obj_set_width(mb, X(520));
    lv_obj_set_style_text_font(mb, fonts::ui20, 0);
    lv_obj_add_event_cb(ok, [](lv_event_t *e) { lv_msgbox_close((lv_obj_t *)lv_event_get_user_data(e)); },
                        LV_EVENT_CLICKED, mb);
    lv_obj_add_event_cb(mb, [](lv_event_t *) {
        g_linkBox = g_linkQr = g_linkText = nullptr;
        // Closed before the phone accepted: stop asking. Once linked, nothing is left to stop.
        if (net::lyricsdevice::link().state != net::lyricsdevice::Link::State::Linked) net::lyricsdevice::cancelLink();
    }, LV_EVENT_DELETE, nullptr);
    g_linkBox = mb;
    g_linkShown = net::lyricsdevice::Link::State::Idle;
    lv_label_set_text(g_linkText, tr(Str::LinkAsking));
}

lv_obj_t *g_sourceDrop = nullptr;
lv_obj_t *g_sourceSub = nullptr;
lv_obj_t *g_lang = nullptr;

// The wake-up's days and the sleep timer, in the panel's language (their English twins in
// wake_alarm.h and net.h are the console's).
const char *daysLabel(uint8_t days) {
    using namespace net::wake;
    if (days & ONCE) return tr(Str::DaysOnce);
    days &= EVERY_DAY;
    return days == EVERY_DAY  ? tr(Str::DaysEveryDay)
           : days == WEEKDAYS ? tr(Str::DaysWeekdays)
           : days == WEEKENDS ? tr(Str::DaysWeekends)
                              : tr(Str::DaysSome);
}

String timerLabel(const net::Snapshot &s, uint32_t now) {
    if (!s.sleepSet) return tr(Str::TimerNone);
    if (s.sleepWaitsSong) return tr(Str::TimerAfterSong);
    int32_t left = (int32_t)(s.sleepEndsAtMs - now);
    if (s.sleepPausing || !s.sleepEndsAtMs || left <= 0) return tr(Str::TimerPausing);
    return i18n::fmt(Str::TimerPauseIn, (int)((left + 59999) / 60000));
}

// Asked in the language chosen: whoever picks it is the one who reads it.
void confirmLanguage(i18n::Lang chosen) {
    lv_obj_t *mb = lv_msgbox_create(nullptr);
    lv_msgbox_add_title(mb, tr(Str::LanguageTitle, chosen));
    lv_msgbox_add_text(mb, tr(Str::LanguageText, chosen));
    lv_obj_t *yes = lv_msgbox_add_footer_button(mb, tr(Str::Restart, chosen));
    lv_obj_t *no = lv_msgbox_add_footer_button(mb, tr(Str::Cancel, chosen));
    lv_obj_set_width(mb, X(560));
    lv_obj_set_style_text_font(mb, fonts::ui20, 0);
    static i18n::Lang s_chosen;
    s_chosen = chosen;
    lv_obj_add_event_cb(yes, [](lv_event_t *e) {
        lv_msgbox_close((lv_obj_t *)lv_event_get_user_data(e));
        settings::setLang((uint8_t)s_chosen);
        board::restart();
    }, LV_EVENT_CLICKED, mb);
    lv_obj_add_event_cb(no, [](lv_event_t *e) {
        lv_msgbox_close((lv_obj_t *)lv_event_get_user_data(e));
        if (g_lang) lv_dropdown_set_selected(g_lang, (int)i18n::lang());
    }, LV_EVENT_CLICKED, mb);
}

// The source list's order on screen.
constexpr settings::SourceKind SOURCE_ROWS[] = {settings::SourceKind::Auto, settings::SourceKind::Companion,
                                                settings::SourceKind::Direct
#if defined(SOURCE_HEOS)
                                                , settings::SourceKind::Heos
#endif
};
constexpr int SOURCE_ROW_COUNT = sizeof SOURCE_ROWS / sizeof SOURCE_ROWS[0];
int sourceRow(settings::SourceKind k) {
    for (int i = 0; i < SOURCE_ROW_COUNT; i++)
        if (SOURCE_ROWS[i] == k) return i;
    return 0;
}

String sourceText(settings::SourceKind k, const String &found) {
    if (k == settings::SourceKind::Auto)
        return found.length() ? found
#if defined(SOURCE_HEOS)
                              : String(tr(Str::SourceAutoSubHeos));
#else
                              : String(tr(Str::SourceAutoSub));
#endif
    if (k == settings::SourceKind::Heos) return tr(Str::SourceHeosSub);
    return tr(Str::MusicFromSub);
}
lv_obj_t *g_lyricsDrop = nullptr;
lv_obj_t *g_lyricsSub = nullptr;

void showLyricsSource() {
    if (!g_lyricsSub) return;
    String url = settings::get().lyricsUrl;
    if (url == "none") lv_label_set_text(g_lyricsSub, tr(Str::LyricsNotLooked));
    else if (url.length()) lv_label_set_text(g_lyricsSub, i18n::fmt(Str::LyricsLookedOn, url.c_str()).c_str());
    else lv_label_set_text(g_lyricsSub, tr(Str::LyricsLookedOnCompanion));
}

// A source owns its connection to its server, so swapping one for the other is a restart.
// `title` replaces the usual question (the header's hi-fi icon asks its own).
void confirmSource(settings::SourceKind kind, const char *title = nullptr) {
    bool direct = kind == settings::SourceKind::Direct, automatic = kind == settings::SourceKind::Auto,
         heos = kind == settings::SourceKind::Heos;
    lv_obj_t *mb = lv_msgbox_create(nullptr);
    lv_msgbox_add_title(mb, title       ? title
                            : automatic ? tr(Str::SourceAutoTitle)
                            : direct    ? tr(Str::SourceDirectTitle)
                            : heos      ? tr(Str::SourceHeosTitle)
                                        : tr(Str::SourceCompanionTitle));
    lv_msgbox_add_text(mb, heos ? tr(Str::SourceHeosText)
#if defined(SOURCE_HEOS)
                           : automatic ? tr(Str::SourceAutoTextHeos)
#else
                           : automatic ? tr(Str::SourceAutoText)
#endif
                           : direct ? tr(Str::SourceDirectText) : tr(Str::SourceCompanionText));
    lv_obj_t *yes = lv_msgbox_add_footer_button(mb, tr(Str::Restart));
    lv_obj_t *no = lv_msgbox_add_footer_button(mb, tr(Str::Cancel));
    lv_obj_set_width(mb, X(600));
    lv_obj_set_style_text_font(mb, fonts::ui20, 0);
    static settings::SourceKind s_kind;
    s_kind = kind;
    lv_obj_add_event_cb(yes, [](lv_event_t *e) {
        lv_msgbox_close((lv_obj_t *)lv_event_get_user_data(e));
        settings::setSource(s_kind);
        board::restart();
    }, LV_EVENT_CLICKED, mb);
    lv_obj_add_event_cb(no, [](lv_event_t *e) {
        lv_msgbox_close((lv_obj_t *)lv_event_get_user_data(e));
        // Put the list back on what is actually in use.
        if (g_sourceDrop) lv_dropdown_set_selected(g_sourceDrop, sourceRow(settings::source()));
    }, LV_EVENT_CLICKED, mb);
}

void confirmForgetWifi() {
    lv_obj_t *mb = lv_msgbox_create(nullptr);
    lv_msgbox_add_title(mb, tr(Str::ForgetWifiTitle));
    lv_msgbox_add_text(mb, tr(Str::ForgetWifiText));
    lv_obj_t *yes = lv_msgbox_add_footer_button(mb, tr(Str::Forget));
    lv_obj_t *no = lv_msgbox_add_footer_button(mb, tr(Str::Cancel));
    lv_obj_set_width(mb, X(560));
    lv_obj_set_style_text_font(mb, fonts::ui20, 0);
    lv_obj_add_event_cb(yes, [](lv_event_t *e) {
        lv_msgbox_close((lv_obj_t *)lv_event_get_user_data(e));
        close();
        settings::forgetWifi();
        net::reconnect();
    }, LV_EVENT_CLICKED, mb);
    lv_obj_add_event_cb(no, [](lv_event_t *e) { lv_msgbox_close((lv_obj_t *)lv_event_get_user_data(e)); },
                        LV_EVENT_CLICKED, mb);
}

void buildRows() {
    // Brightness: live preview while dragging, saved on release.
    lv_obj_t *r = row(tr(Str::Brightness));
    g_brightness = lv_slider_create(r);
    lv_obj_set_width(g_brightness, X(300));
    lv_slider_set_range(g_brightness, 10, 100);
    lv_slider_set_value(g_brightness, settings::brightness(), LV_ANIM_OFF);
    lv_obj_set_style_bg_color(g_brightness, lv_color_hex(COL_ACCENT), LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(g_brightness, lv_color_hex(COL_TEXT), LV_PART_KNOB);
    lv_obj_add_event_cb(g_brightness, [](lv_event_t *) {
        if (g_hooks.brightnessPreview) g_hooks.brightnessPreview(lv_slider_get_value(g_brightness));
    }, LV_EVENT_VALUE_CHANGED, nullptr);
    lv_obj_add_event_cb(g_brightness, [](lv_event_t *) { settings::setBrightness(lv_slider_get_value(g_brightness)); },
                        LV_EVENT_RELEASED, nullptr);

    // Colour warmth: live while dragging, saved on release.
    lv_obj_t *wsub = nullptr;
    r = row(tr(Str::Warmth), nullptr, &wsub);
    lv_label_set_text(wsub, tr(Str::WarmthSub));
    g_warmth = lv_slider_create(r);
    lv_obj_set_width(g_warmth, X(300));
    lv_slider_set_range(g_warmth, 0, 100);
    lv_slider_set_value(g_warmth, settings::warmth(), LV_ANIM_OFF);
    lv_obj_set_style_bg_color(g_warmth, lv_color_hex(0xFFB060), LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(g_warmth, lv_color_hex(COL_TEXT), LV_PART_KNOB);
    lv_obj_add_event_cb(g_warmth, [](lv_event_t *) { board::setWarmth(lv_slider_get_value(g_warmth)); },
                        LV_EVENT_VALUE_CHANGED, nullptr);
    lv_obj_add_event_cb(g_warmth, [](lv_event_t *) { settings::setWarmth(lv_slider_get_value(g_warmth)); },
                        LV_EVENT_RELEASED, nullptr);

    // Sleep timer: its own page (also the header's ring and a hold on play/pause).
    lv_obj_t *sub = nullptr;
    r = row(tr(Str::SleepTimer), nullptr, &g_timerSub);
    lv_label_set_text(g_timerSub, tr(Str::TimerNone));
    button(r, tr(Str::Open), [](lv_event_t *) { g_hooks.openSleepTimer(); });
    r = row(tr(Str::WakeUp), nullptr, &g_wakeSub);
    lv_label_set_text(g_wakeSub, tr(Str::Off));
    button(r, tr(Str::Open), [](lv_event_t *) { g_hooks.openWake(); });

    // Night screen: dimmer and warmer in the evening, until the morning.
    r = row(tr(Str::NightScreen), nullptr, &sub);
    lv_label_set_text(sub, tr(Str::NightScreenSub));
    int nsel = 0;
    for (int i = 0; i < 5; i++)
        if (NIGHT_CHOICES[i] == settings::nightFrom()) nsel = i;
    g_night = dropdown(r, tr(Str::NightChoices), nsel, [](lv_event_t *) {
        settings::setNightFrom(NIGHT_CHOICES[lv_dropdown_get_selected(g_night)]);
    });

    // Screen off after (it always dims after a minute without playback).
    r = row(tr(Str::ScreenOff), nullptr, &sub);
    lv_label_set_text(sub, tr(Str::ScreenOffSub));
    int sel = 2;
    for (int i = 0; i < 5; i++)
        if (SLEEP_CHOICES[i] == settings::sleepMin()) sel = i;
    g_sleep = dropdown(r, tr(Str::SleepChoices), sel, [](lv_event_t *) {
        settings::setSleepMin(SLEEP_CHOICES[lv_dropdown_get_selected(g_sleep)]);
    });

    // Lyrics lead.
    r = row(tr(Str::LyricsAhead), nullptr, &sub);
    lv_label_set_text(sub, tr(Str::LyricsAheadSub));
    lv_obj_t *box = lv_obj_create(r);
    lv_obj_remove_style_all(box);
    lv_obj_set_size(box, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(box, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(box, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(box, X(10), 0);
    button(box, LV_SYMBOL_MINUS, [](lv_event_t *) { stepLead(-50); });
    g_leadValue = label(box, fonts::ui20, COL_TEXT);
    lv_obj_set_width(g_leadValue, X(90));
    lv_obj_set_style_text_align(g_leadValue, LV_TEXT_ALIGN_CENTER, 0);
    button(box, LV_SYMBOL_PLUS, [](lv_event_t *) { stepLead(+50); });
    showLead();

    g_swBackdrop = switchRow(tr(Str::Backdrop), settings::backdrop(),
                             [](lv_event_t *e) { settings::setBackdrop(checked(e)); });
    g_swScroll = switchRow(tr(Str::SmoothScroll), settings::scroll(),
                           [](lv_event_t *e) { settings::setScroll(checked(e)); });
    g_swClock = switchRow(tr(Str::ClockIdle), settings::clock(),
                          [](lv_event_t *e) { settings::setClock(checked(e)); });
#if defined(SOURCE_HEOS)
    // Automatic source: a HEOS player on its HDMI or optical input "plays" for as long as the TV
    // is on. Off: the panel does not move to it on its own (it is still in the zone list).
    g_swHifiInputs = switchRow(tr(Str::FollowTv), settings::hifiInputs(),
                               [](lv_event_t *e) { settings::setHifiInputs(checked(e)); });
#endif

    // Time zone (for the clock).
    r = row(tr(Str::TimeZone));
    String opts = tr(Str::TzNames), cur = settings::tz();
    int tzSel = -1;
    for (int i = 0; i < TZ_COUNT; i++)
        if (cur == TZ_CHOICES[i]) tzSel = i;
    if (tzSel < 0) {   // set on the console to something else: keep it visible
        opts += "\n";
        opts += tr(Str::TzCustom);
        tzSel = TZ_COUNT;
    }
    g_tz = dropdown(r, opts, tzSel, [](lv_event_t *) {
        uint32_t i = lv_dropdown_get_selected(g_tz);
        if (i < (uint32_t)TZ_COUNT) settings::setTz(TZ_CHOICES[i]);
        applyTz();
    });

    r = row(tr(Str::ColourTest), nullptr, &sub);
    lv_label_set_text(sub, tr(Str::ColourTestSub));
    button(r, tr(Str::Show), [](lv_event_t *) { showColourTest(); });

    // Where the music information comes from, and where the lyrics come from. Both are shown
    // whatever the board, because a panel has to be usable with no console attached.
    r = row(tr(Str::MusicFrom), nullptr, &g_sourceSub);
    setText(g_sourceSub, sourceText(settings::source(), net::snapshot().sourceNote));
    String sourceOpts = tr(Str::SourceChoices);
#if defined(SOURCE_HEOS)
    sourceOpts += tr(Str::SourceChoiceHeos);
#endif
    g_sourceDrop = dropdown(r, sourceOpts, sourceRow(settings::source()), [](lv_event_t *) {
        settings::SourceKind chosen = SOURCE_ROWS[lv_dropdown_get_selected(g_sourceDrop)];
        if (chosen == settings::source()) return;
        confirmSource(chosen);
    });

    r = row(tr(Str::Lyrics), nullptr, &g_lyricsSub);
    showLyricsSource();
    {
        String url = settings::get().lyricsUrl;
        int sel = url == "none" ? 1 : 0;
        g_lyricsDrop = dropdown(r, tr(Str::LyricsChoices), sel, [](lv_event_t *) {
            settings::setLyricsUrl(lv_dropdown_get_selected(g_lyricsDrop) == 1 ? "none" : "");
            net::lyricsrc::forgetDiscovered();
            net::relookupLyrics();
            showLyricsSource();
        });
        // A lyrics server of one's own is typed on the setup page, not here: it is a URL.
        if (url.length() && url != "none") lv_obj_set_hidden(g_lyricsDrop, true);
    }

    r = row(tr(Str::Zone), nullptr, &sub);
    lv_label_set_text(sub, tr(Str::ZoneSub));
    button(r, tr(Str::Choose), [](lv_event_t *) {
        close();
        if (g_hooks.openZones) g_hooks.openZones();
    });

    r = row("Wi-Fi", &g_wifiTitle);
    lv_obj_t *wifiBox = lv_obj_create(r);
    lv_obj_remove_style_all(wifiBox);
    lv_obj_set_size(wifiBox, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(wifiBox, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(wifiBox, X(10), 0);
    button(wifiBox, tr(Str::ChangeEllipsis), [](lv_event_t *) {
        close();
        if (g_hooks.openWifi) g_hooks.openWifi();
    });
    button(wifiBox, tr(Str::ForgetEllipsis), [](lv_event_t *) { confirmForgetWifi(); });

    r = row(tr(Str::SettingsPage), nullptr, &g_pageSub);
    showPageAddress();
    button(r, tr(Str::QrCode), [](lv_event_t *) { showPageQrBox(); });

    lv_obj_t *linkSub = nullptr;
    r = row(tr(Str::LinkRow), nullptr, &linkSub);
    lv_label_set_text(linkSub, tr(Str::LinkRowSub));
    button(r, tr(Str::LinkButton), [](lv_event_t *) { showLinkBox(); });

    r = row(tr(Str::Firmware), &g_fwTitle, &g_fwStatus);
    g_fwButton = button(r, tr(Str::CheckNow), [](lv_event_t *) {
        if (g_updateAvailable) {
            close();
            if (g_hooks.confirmUpdate) g_hooks.confirmUpdate();
        } else {
            ota::requestCheck();
        }
    }, &g_fwButtonLabel);

    if (i18n::LANG_COUNT > 1) {
        // The panel's language: read once at boot, so a change is a restart.
        r = row(tr(Str::Language));
        g_lang = dropdown(r, tr(Str::LanguageChoices), (int)i18n::lang(), [](lv_event_t *) {
            i18n::Lang chosen = (i18n::Lang)lv_dropdown_get_selected(g_lang);
            if (chosen != i18n::lang()) confirmLanguage(chosen);
        });
    }

    r = row(tr(Str::About), nullptr, &g_about);
}

lv_obj_t *patch(lv_obj_t *parent, int x, int y, int w, int h, uint32_t colour, const char *name) {
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    // Design-grid rectangle, scaled edge by edge so neighbouring patches never leave a seam.
    lv_obj_set_pos(o, X(x), Y(y));
    lv_obj_set_size(o, X(x + w) - X(x), Y(y + h) - Y(y));
    lv_obj_set_style_bg_color(o, lv_color_hex(colour), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_clickable(o, false);
    if (name) {
        uint32_t r = (colour >> 16) & 0xFF, g = (colour >> 8) & 0xFF, b = colour & 0xFF;
        lv_obj_t *l = label(o, fonts::ui16, r * 3 + g * 6 + b > 1200 ? 0x000000 : 0xFFFFFF, name);
        lv_obj_align(l, LV_ALIGN_BOTTOM_LEFT, X(6), -Y(4));
    }
    return o;
}

// Full-screen test card: a big white, greys, primaries and a skin tone, with the warmth slider.
void buildColourTest() {
    g_colourTest = lv_obj_create(lv_obj_get_parent(g_root));
    lv_obj_remove_style_all(g_colourTest);
    lv_obj_set_size(g_colourTest, SCREEN_W, SCREEN_H);
    lv_obj_set_style_bg_color(g_colourTest, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(g_colourTest, LV_OPA_COVER, 0);
    lv_obj_set_scrollable(g_colourTest, false);
    lv_obj_set_clickable(g_colourTest, true);
    patch(g_colourTest, 0, 0, 400, 200, 0xFFFFFF, tr(Str::ColWhite));
    patch(g_colourTest, 400, 0, 134, 200, 0xC0C0C0, "75 %");
    patch(g_colourTest, 534, 0, 133, 200, 0x808080, "50 %");
    patch(g_colourTest, 667, 0, 133, 200, 0x404040, "25 %");
    const struct { uint32_t c; const char *n; } row2[] = {
        {0xFF0000, tr(Str::ColRed)}, {0x00FF00, tr(Str::ColGreen)}, {0x0000FF, tr(Str::ColBlue)},
        {0xFFFF00, tr(Str::ColYellow)}, {0x00FFFF, tr(Str::ColCyan)}, {0xFF00FF, tr(Str::ColMagenta)},
        {0xE0AC8A, tr(Str::ColSkin)}, {0x8A9A5B, tr(Str::ColOlive)}};
    for (int i = 0; i < 8; i++) patch(g_colourTest, i * 100, 200, 100, 120, row2[i].c, row2[i].n);
    lv_obj_t *grad = patch(g_colourTest, 0, 320, 800, 50, 0x000000, nullptr);
    lv_obj_set_style_bg_grad_color(grad, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_bg_grad_dir(grad, LV_GRAD_DIR_HOR, 0);

    g_ctValue = label(g_colourTest, fonts::ui20, COL_TEXT, "");
    lv_obj_set_pos(g_ctValue, X(24), Y(400));
    g_ctSlider = lv_slider_create(g_colourTest);
    lv_obj_set_size(g_ctSlider, X(420), S(16));
    lv_obj_set_pos(g_ctSlider, X(190), Y(406));
    lv_slider_set_range(g_ctSlider, 0, 100);
    lv_obj_set_style_bg_color(g_ctSlider, lv_color_hex(0xFFB060), LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(g_ctSlider, lv_color_hex(COL_TEXT), LV_PART_KNOB);
    lv_obj_set_style_pad_all(g_ctSlider, S(8), LV_PART_KNOB);
    lv_obj_add_event_cb(g_ctSlider, [](lv_event_t *) {
        int v = lv_slider_get_value(g_ctSlider);
        board::setWarmth(v);
        lv_label_set_text(g_ctValue, i18n::fmt(Str::WarmthValue, v).c_str());
    }, LV_EVENT_VALUE_CHANGED, nullptr);
    lv_obj_add_event_cb(g_ctSlider, [](lv_event_t *) {
        settings::setWarmth(lv_slider_get_value(g_ctSlider));
        lv_slider_set_value(g_warmth, settings::warmth(), LV_ANIM_OFF);
    }, LV_EVENT_RELEASED, nullptr);
    lv_obj_t *done = button(g_colourTest, tr(Str::Done), [](lv_event_t *) { lv_obj_set_hidden(g_colourTest, true); });
    lv_obj_align(done, LV_ALIGN_BOTTOM_RIGHT, -X(20), -Y(24));
    lv_obj_set_hidden(g_colourTest, true);
}

}  // namespace

void build(lv_obj_t *scr, const Hooks &hooks) {
    g_hooks = hooks;
    g_root = lv_obj_create(scr);
    lv_obj_remove_style_all(g_root);
    lv_obj_set_size(g_root, SCREEN_W, SCREEN_H);
    lv_obj_set_style_bg_color(g_root, lv_color_hex(COL_BG), 0);
    lv_obj_set_style_bg_opa(g_root, LV_OPA_COVER, 0);
    lv_obj_set_scrollable(g_root, false);
    lv_obj_set_clickable(g_root, true);   // modal

    lv_obj_t *h = label(g_root, fonts::lyricsOther, COL_TEXT, tr(Str::Settings));
    lv_obj_set_pos(h, X(32), Y(20));
    lv_obj_t *x = lv_button_create(g_root);
    lv_obj_set_size(x, S(64), S(64));
    lv_obj_set_style_radius(x, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_shadow_width(x, 0, 0);
    lv_obj_set_style_bg_color(x, lv_color_hex(COL_BTN), 0);
    lv_obj_set_style_bg_color(x, lv_color_hex(COL_ACCENT), LV_STATE_PRESSED);
    lv_obj_t *xl = label(x, fonts::icons, COL_TEXT, LV_SYMBOL_CLOSE);
    lv_obj_center(xl);
    lv_obj_align(x, LV_ALIGN_TOP_RIGHT, -X(20), Y(12));
    lv_obj_add_event_cb(x, [](lv_event_t *) { close(); }, LV_EVENT_CLICKED, nullptr);

    g_list = lv_obj_create(g_root);
    lv_obj_remove_style_all(g_list);
    lv_obj_set_size(g_list, SCREEN_W - 2 * X(20), Y(386));
    lv_obj_set_pos(g_list, X(20), Y(88));
    lv_obj_set_flex_flow(g_list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(g_list, Y(8), 0);
    lv_obj_set_style_pad_bottom(g_list, Y(16), 0);
    lv_obj_set_scroll_dir(g_list, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(g_list, LV_SCROLLBAR_MODE_ACTIVE);
    buildRows();
    lv_obj_set_hidden(g_root, true);
}

void open() {
    // Values may have changed from the console since the screen was built.
    lv_slider_set_value(g_brightness, settings::brightness(), LV_ANIM_OFF);
    lv_slider_set_value(g_warmth, settings::warmth(), LV_ANIM_OFF);
    lv_obj_set_state(g_swBackdrop, LV_STATE_CHECKED, settings::backdrop());
    lv_obj_set_state(g_swScroll, LV_STATE_CHECKED, settings::scroll());
    lv_obj_set_state(g_swClock, LV_STATE_CHECKED, settings::clock());
#if defined(SOURCE_HEOS)
    lv_obj_set_state(g_swHifiInputs, LV_STATE_CHECKED, settings::hifiInputs());
#endif
    showLead();
    lv_obj_scroll_to_y(g_list, 0, LV_ANIM_OFF);
    lv_obj_set_hidden(g_root, false);
}

void close() {
    if (g_root) lv_obj_set_hidden(g_root, true);
    if (g_colourTest) lv_obj_set_hidden(g_colourTest, true);
}

bool isOpen() { return (g_root && !lv_obj_is_hidden(g_root)) || (g_colourTest && !lv_obj_is_hidden(g_colourTest)); }

// Called when the page asks for the code: the QR has done its job, and nothing should stand
// between the reader and the six digits.
void showPageQr() { showPageQrBox(); }
void askSource(settings::SourceKind kind, const char *title) { confirmSource(kind, title); }

void closePageQr() {
    if (!g_pageQr) return;
    lv_obj_t *mb = g_pageQr;
    g_pageQr = nullptr;
    lv_msgbox_close(mb);
}

void showColourTest() {
    if (!g_colourTest) buildColourTest();
    lv_slider_set_value(g_ctSlider, settings::warmth(), LV_ANIM_OFF);
    lv_label_set_text(g_ctValue, i18n::fmt(Str::WarmthValue, (int)settings::warmth()).c_str());
    lv_obj_set_hidden(g_colourTest, false);
}

void refresh(const net::Snapshot &s, const ota::Status &o) {
    updateLinkBox();   // its own box, open or not over the settings
    if (!isOpen()) return;
    if (g_wakeSub) {
        char buf[80];
        if (!settings::wakeOn()) snprintf(buf, sizeof buf, "%s", tr(Str::Off));
        else snprintf(buf, sizeof buf, "%u:%02u, %s%s", (unsigned)(settings::wakeMinute() / 60),
                      (unsigned)(settings::wakeMinute() % 60), daysLabel(settings::wakeDays()),
                      settings::wakeSkip() ? tr(Str::WakeNextSkipped) : "");
        String sub = buf;
        if (settings::wakeOn() && settings::wakeZoneName().length()) sub += ", " + settings::wakeZoneName();
        setText(g_wakeSub, sub);
    }
    if (g_timerSub) {
        setText(g_timerSub, timerLabel(s, millis()));
    }
    settings::Settings st = settings::get();
    setText(g_wifiTitle, i18n::fmt(Str::WifiTitle, st.wifiSsid.length() ? st.wifiSsid.c_str() : tr(Str::NotSet)));
    setText(g_fwTitle, i18n::fmt(Str::FirmwareTitle, FW_VERSION));
    g_updateAvailable = o.state == ota::State::Available;
    String status;
    switch (o.state) {
        case ota::State::Idle: status = tr(Str::FwIdle); break;
        case ota::State::Checking: status = tr(Str::FwChecking); break;
        case ota::State::UpToDate:
            status = o.latest.length() ? i18n::fmt(Str::FwUpToDateLatest, o.latest.c_str()) : String(tr(Str::FwUpToDate));
            break;
        case ota::State::Available: status = i18n::fmt(Str::FwAvailable, o.latest.c_str()); break;
        case ota::State::Downloading:
            status = o.sent ? i18n::fmt(Str::FwReceiving, (int)o.percent)
                            : i18n::fmt(Str::FwDownloading, o.latest.c_str(), (int)o.percent);
            break;
        case ota::State::Installed: status = tr(Str::FwInstalled); break;
        case ota::State::Failed: status = i18n::fmt(Str::FwFailed, o.error.c_str()); break;
    }
    setText(g_fwStatus, status);
    if (g_sourceSub) setText(g_sourceSub, sourceText(st.source, s.sourceNote));
    setText(g_fwButtonLabel, g_updateAvailable ? i18n::fmt(Str::FwInstall, o.latest.c_str()) : String(tr(Str::CheckNow)));
    unsigned ramKb = (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024);
    // "Companion" was true of the only source there used to be; in direct mode that address is
    // the music server itself. And the panel is the only place someone holds this product: it
    // should be able to say where it comes from, without a search engine.
    // The board goes first: three different 7" boards run this firmware, the Firmware row above
    // gives only a version, and someone opening an issue has no other way to say which one they
    // hold. BOARD_NAME is already in the image (the boot line and the WRONG BOARD guard use it),
    // so naming it here costs the format string and nothing else.
    setText(g_about, i18n::fmt(Str::AboutText, board::BOARD_NAME, net::hostName().c_str(),
                               s.staIp.length() ? s.staIp.c_str() : "-",
                               s.companion.length() ? s.companion.c_str() : tr(Str::Searching), ramKb));
}

void applyTz() {
    setenv("TZ", settings::tz().c_str(), 1);
    tzset();
}

}  // namespace settingsui
