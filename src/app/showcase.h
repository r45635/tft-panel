// Showcase content for screenshots, the user guide and promotion: an invented track, lyrics,
// zones and a generated cover, so no copyrighted lyrics or artwork and nothing personal (zone
// names, setup password) ever ends up in a picture. Fed through the normal UI path.
#pragma once

#include "../net/net.h"

namespace showcase {

// The invented "now playing" state, at `positionMs` (frozen: the UI keeps it still).
net::Snapshot make(int32_t positionMs);

// Whether make() plays through a group of two outputs ("Living Room + 1": the living room and a
// muted kitchen amplifier in dB), for the volume popup's group picture.
void groupVolume(bool on);
// Whether make() carries a running sleep timer (23 min left), for the header's reminder.
void sleepTimer(bool on);
// Whether make() has a hi-fi beside the music server (the automatic choice with HEOS players):
// the zone list then shows both sides.
void hifiZones(bool on);

// Same state as the setup portal would show it, with an invented network and password.
void fakePortal(net::Snapshot &s);

// The moment after the Wi-Fi is given and before anything plays — the one a first-time user
// worries about, so the guide can show it rather than describe it. `screen`: "searching"
// (nothing found yet), "found-companion" (waiting for a server too) or "pairing" (a server
// found, waiting to be enabled in its settings).
void fakeSearching(net::Snapshot &s, const String &screen);
// Playing through the companion while the server waits for its approval: the one-time hint.
void fakePairingHint(net::Snapshot &s);

}  // namespace showcase
