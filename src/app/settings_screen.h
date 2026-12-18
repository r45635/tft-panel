// On-screen settings (gear button in the controls bar): everything a user may need without
// the serial console. Each change is saved to NVS at once.
#pragma once

#include <lvgl.h>

#include "../net/net.h"
#include "../net/ota.h"
#include "../net/settings.h"

namespace settingsui {

// What the settings screen needs from the main UI.
struct Hooks {
    void (*brightnessPreview)(int percent);   // live backlight while the slider moves
    void (*openZones)();                      // the zone picker
    void (*confirmUpdate)();                  // the firmware update confirmation
    void (*openWifi)();                       // the on-screen Wi-Fi setup
    void (*openSleepTimer)();                 // the sleep timer's page
    void (*openWake)();                       // the wake-up's page
};

void build(lv_obj_t *scr, const Hooks &hooks);
void open();
void close();
bool isOpen();
void showColourTest();   // the colour test card (also from the console: colours)
void showPageQr();       // the address QR dialog (console: settings qr)
void closePageQr();      // the address QR dialog, closed when the code must be read instead
void askSource(settings::SourceKind kind, const char *title);   // switch source? (restarts)

// Live values (Wi-Fi, firmware, about); cheap when nothing changed.
void refresh(const net::Snapshot &s, const ota::Status &o);

// Applies the stored time zone to the C library (localtime). Call at boot and on change.
void applyTz();

}  // namespace settingsui
