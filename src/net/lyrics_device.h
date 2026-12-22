// Lyrics from TextFromTrack: the box on the setup portal and the panel's page (a token for this
// panel, no account), and linking the panel to the listener's own account by a QR code
// (rules and reasons: lyrics_device_rules.h).
#pragma once

#include <Arduino.h>

namespace net::lyricsdevice {

bool optedIn();             // the fallback lyrics server is TFT-LYRICS-API
void setOptIn(bool on);     // the box: sets or takes away that server (and a device token)
void tick(uint32_t now);    // net task, Wi-Fi up: a device token when due, a link in progress

// Linking to an account: the panel shows `url` as a QR and `code` in words; the listener opens
// it on a phone, signs in and accepts; the panel then holds a token of that account.
struct Link {
    enum class State : uint8_t { Idle, Asking, Waiting, Linked, Failed };
    State state = State::Idle;
    String code, url;
    String problem;          // Failed: what went wrong, for the screen ("" = the code expired)
    uint32_t expiresAt = 0;  // millis()
};
void startLink();    // any task; the net task asks the platform
void cancelLink();   // any task: stop asking (the box was closed)
Link link();         // a copy, for the screen and the console

}  // namespace net::lyricsdevice
