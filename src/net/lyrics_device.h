// Lyrics from TextFromTrack without an account: the box on the setup portal and the panel's page,
// and the one request it allows (rules and reasons: lyrics_device_rules.h).
#pragma once

#include <Arduino.h>

namespace net::lyricsdevice {

bool optedIn();             // the fallback lyrics server is TFT-LYRICS-API
void setOptIn(bool on);     // the box: sets or takes away that server (and a device token)
void tick(uint32_t now);    // net task, Wi-Fi up: asks the platform for a token when one is due

}  // namespace net::lyricsdevice
