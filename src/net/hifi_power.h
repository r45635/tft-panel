// The net task's side of hi-fi power (src/net/hifi.h has the protocol and why): finding the
// HEOS players on the network, switching them and the amplifier they drive, keeping their power
// state in the snapshot. Net task only, except the three requests the UI and console queue
// (net::hifiPower / hifiWatch / hifiScan).
#pragma once

#include <Arduino.h>

namespace net::hifi {

void tick(uint32_t now);   // from the net task's loop, Wi-Fi or not

// A player heard on the network, the one switched on if any is known to be: its announced name
// and IPv4 into `name` and `ip`. false when none was heard yet. No request, no scan. Any player
// serves the HEOS socket: one in network standby answers it like an awake one (a DNP-2000NE,
// 2026-12-15), so the preference only spares a player that may be about to sleep.
bool knownPlayer(String &name, String &ip);

// Power of the player `device` (its announced name): 1 on, 0 standby, -1 not found / no answer.
// Blocks for one request (~100 ms; up to a scan of ~2 s when the player is not known yet).
int8_t powerState(const String &device);
// Switches the player and its amplifier on now: the amplifier follows AMP_AFTER_PLAYER_MS later.
// false = the player did not answer.
bool switchOn(const String &device);
// Switches the amplifier off, then the player, at `atMs` (millis()), unless the zone `zoneId`
// plays again by then: someone pressed play after the sleep timer paused it.
void switchOffAt(const String &device, uint32_t atMs, const String &zoneId);

}  // namespace net::hifi
