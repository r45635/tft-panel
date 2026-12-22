# Architecture

## What TFT Panel is

A dedicated 7" touch screen for the living room: a **remote nobody has to unlock**. It drives
play/pause/skip/volume/zone and the library, shows the cover and the **synced lyrics** of what is
playing in Roon, and becomes a clock with the weather when the music stops.

It reads what is playing in one of two ways, chosen at setup and switchable later. By default it is
a **client of the TextFromTrack Roon Companion** ([r45635/roon.app.textfromtrack.com](https://github.com/r45635/roon.app.textfromtrack.com))
over its LAN HTTP API — the same contract the Apple Watch remote uses. In **direct mode** it is its
own extension of the music server, through `tft-core-client`, and needs no companion.

```
 companion mode   Roon Core ──(extension API)── TFT Companion (Node, :3888) ──HTTP/JSON── TFT Panel
                                                     └─ lyrics: local .lrc / tags / LRCLIB mirror / TextFromTrack

 direct mode      Roon Core ──(discovery + extension API over a WebSocket)──────────────── TFT Panel
                                                                                             └─ lyrics: a companion it finds (which may be paired with nothing: ROON_ENABLED=false), or any LRCLIB-compatible server
```

- The panel talks to a server of ours only when the listener asks for it: TFT-LYRICS-API as the
  fallback lyrics server, either typed with their own TextFromTrack token, or by ticking *Lyrics
  from TextFromTrack* on the setup portal or the panel's page (since 2026-12-22). That box sets the
  same address, and while no token is set the panel asks the platform once for a **device token**
  (`POST https://app.textfromtrack.com/api/v1/devices`, `{"kind":"tft-panel"}`): no account, 250
  lookups a day per panel, counted by the service's gate; a personal token typed later replaces it.
  Unticking takes the address and the device token away. Rules and their host test:
  `src/net/lyrics_device_rules.h`, `test/test_lyrics_device`. Never a key of ours in the firmware
  or the repo, nothing asked by default, and the panel stores no lyrics.
- **Linking the panel to the listener's own account** (Settings → *TextFromTrack account* → *Link…*,
  or `lyrics link` on the console): the panel posts `https://app.textfromtrack.com/api/v1/devices/link`
  (Bearer = its device token, if any) and shows the answer's page as a QR with its code (10 minutes,
  one use). It polls `…/devices/link/poll` with the poll secret (RAM only, never logged) at the
  interval given; when the listener has accepted on that page, the answer carries a lyrics token of
  their account, which the panel stores as its lyrics token with the TFT-LYRICS-API address (the
  device token is revoked by the platform). 410 or expiry ends it; closing the box cancels it.
- Whatever answers is the single source of truth; the panel is stateless apart from its settings
  (Wi-Fi, source, server address and pairing, lyrics server, chosen zone, brightness, weather town,
  news feed) in NVS.
- Lyrics are their own question in direct mode: the music server exposes none (checked 2026-11-14),
  so the panel climbs a ladder (`src/net/lyrics_ladder.h`, host-tested): a companion found on the
  network first, else the fallback LRCLIB-compatible server typed on its page, else nothing — said
  on the screen and on the page, and looked for again once a minute. A companion run with
  `ROON_ENABLED=false` is a lyrics server and nothing else — no pairing, nothing to enable in Roon.
  Its mDNS TXT record carries `api=get` since v0.7.1: the panel then asks LRCLIB's `/api/get`, which
  the companion answers from the player's own chain (local files, corrections, per-track offset);
  an older companion is asked its `/api/lrclib/lookup`. The fallback server is asked `/api/get`.
- Name never contains "Roon" (Roon Labs trademark).
- 🪤 **mDNS gives several addresses and the first is not always usable.** A Mac announces every
  interface it has: a laptop with a dock or a second adapter often lists a self-assigned
  `169.254.x.x` before its real one, and ESPmDNS hands back only the first IPv4 of an answer. Both
  discovery paths go through `internal::mdnsServiceUrl` (`src/net/net.cpp`), which walks the whole
  list from the IDF, refuses link-local, and prefers an address on the panel's own /24. Symptom
  before the fix: lyrics that worked one evening and not the next, with nothing to see.
- Every HTTP request the panel makes says `TFT-Panel/<version>` as its user agent
  (`src/net/http_get.cpp`). 🪤 The Arduino default, `ESP32HTTPClient`, is accepted and then never
  answered by some CDNs in front of news feeds (cbc.ca behind Akamai: the connection opens, no
  header ever arrives, and it reads here as a read timeout). A plain product name gets through;
  a URL in parentheses after it does not. Nothing identifying the owner goes in it.
- The same requests follow redirects themselves (`src/net/http_redirect.h`, host test
  `test/test_http_redirect`): 301, 302, 303, 307 and 308, from http to https, to another host, to a
  relative address, at most 5 hops. 🪤 Arduino's own following refuses a change of scheme, a 308
  and a relative `Location`, so an old feed address such as `http://www.lemonde.fr/rss/une.xml`
  showed only `HTTP 301`. A bearer token goes along only while the origin (scheme, host, port)
  stays that of the address typed: never to another server, never in clear.

## Companion API contract (as of companion v0.5.15)

| Need | Endpoint | Notes |
|---|---|---|
| Zones | `GET /api/roon/zones` | `outputs[].volume` can be `null`; volumes are `db` or `incremental` |
| Now playing | `GET /api/roon/now-playing?zone_id=` | position in whole seconds → extrapolate locally |
| Lyrics | `GET /api/lyrics/current?zone_id=` | `offset_ms` > 0 = shown later → lyric time = position − offset |
| Control | `POST /api/roon/control` | always send `zone_id`; 404 on an idle zone |
| Seek | `POST /api/roon/seek` `{zone_id, how: "absolute", seconds}` | whole seconds; only when now-playing says `is_seek_allowed` |
| Cover | `GET /api/roon/image/:key?scale=fit&width=&height=` | ask for the exact pixel size; JPEG decoded on device |
| Queue | `GET /api/roon/queue?zone_id=` | playing track first, at most 20 items; 404 = nothing loaded |
| Play from here | `POST /api/roon/queue/play` | `{queue_item_id, zone_id}`; no route removes, moves or clears items |
| Group / ungroup | `POST /api/roon/group`, `/ungroup` | `{output_ids}` from `GET /zones`; the first output's queue plays on |

Rules learned on the watch client:
- **Always pass `zone_id`. Never call `POST /api/roon/active-zone`** — it is global to the
  companion and would change the zone for every other client.
- The companion guards accept a no-Origin client and an IP or `.local` Host (`hostGuard` in
  `src/utils/requestGuards.js`), so an ESP32 can call it as is. Optional `ACCESS_TOKEN` must be supported.
- No push channel for playback yet → poll (1–2 s) and extrapolate the position between polls.
  A companion SSE/WebSocket endpoint is a later improvement (the ESP32 can hold one, the watch cannot).
- Discovery: the companion announces Bonjour `_textfromtrack._tcp` (TXT `hostname` + port);
  the ESP32 can browse mDNS itself.

## Firmware layers

| Layer | Path | Role |
|---|---|---|
| Board | `src/board/` | one layer per screen behind `board.h`: pins, touch, panel driver (`esp_lcd`), LVGL glue, backlight, colour warmth |
| Layout | `src/layout.h` | screen size and the 800×480 design grid's scaling (`X`, `Y`, `S`) |
| Net | `src/net/` | settings (NVS), Wi-Fi + setup portal, OTA, and the **source** behind `source.h` that answers "what is playing" |
| App | `src/app/` | lyrics model (LRC), fonts, covers, screens (setup, now playing, settings; bring-up via `bringup`) |

**Sources.** `src/net/source.h` is the only thing the net task knows about where the music
information comes from. `source_companion.*` is the TextFromTrack companion over its LAN HTTP API,
which is what the panel has always used; `source_roon.*` (built where `-DSOURCE_ROON` is set) is the
direct mode, which discovers the server, pairs with it once, subscribes to its zones and is pushed
a position about once a second; `source_heos.*` (built where `-DSOURCE_HEOS` is set: all three boards)
follows a **HEOS player** (Denon, Marantz) over its CLI socket (`heos.h`, port 1255): the player says
what it plays whoever sends it - Spotify Connect, AirPlay, Bluetooth, a radio, its inputs - so the
music server's blind spot (*Paused* while Spotify plays into the amplifier) is covered without any
account, token or approval from the streaming service. Every player is a zone with one output, its
own volume; the player pushes state, track and position as events and is asked again every few
seconds. No library, queue, grouping or seek there, and lyrics climb the ladder as in direct mode.
It is a choice by hand (`source heos`), and `auto` lays it over the companion/server choice
(`source_choice.h`): while a player plays and the music source does not, the panel follows the
player, and comes back as soon as the server plays or a minute after the hi-fi stopped; the
sources not in use are asked quietly for whether a zone of theirs plays. The zone list shows
the side not in use too (`Snapshot::otherZones`, from `Source::zoneList()`); a zone picked there
moves the panel (`Chooser::pick`) and holds it until the side it left *starts* playing again. A
hi-fi player picked that way is not written as the pin, which stays the music server's. Two kinds of
"playing" on a player are not another source: the music server's own stream (Roon pushes to a HEOS
player as a local source, sid 1024: `heos::fromServer` matches it against the server's zone titles
every 2 s, `refreshHeosFilter`) is neither counted nor listed, and a player's own inputs (HDMI,
optical, AUX: `heos::isInput`) count only with the *Follow the TV on the hi-fi* setting
(`hifi_inputs`, off by default; a TV "plays" all evening). The wake-up (`net.cpp`, pure parts in
`wake_alarm.h`) rings on either side of the zone list, and a HEOS player can be told to play a
URL (`browse/play_stream`): the wake-up's radio, and its backup when a server zone stays silent. Lyrics sit beside
all of them, in `lyrics_source.*`. The net task keeps
everything that is the same whatever answers: the snapshot and its version counter, the position
clock, the track change, the covers, the lyrics retries, the command queue and the status line. A
source only discovers a server, reads it, and calls the `publish*` functions of `net_internal.h`.
It also builds the cover URLs, because the cover task runs on another core and must never read a
source's address while the net task changes it.

**Which source.** Chosen by hand (page, settings screen, console `source`), it is fixed. `auto`,
the default on a new panel, asks both all along and `sourcechoice::Chooser` (`source_choice.h`)
decides: a companion plays at once, once it hands over its zones (one running as a lyrics server
only, `ROON_ENABLED=false`, answers them 503: it still gives lyrics, never music); a music server that has accepted the panel takes over (lyrics
then come from a companion through the lyrics setting's default); waiting for that approval never
keeps the music off, since the server's pairing goes on behind the companion (the source not in use
is asked quietly: what it would publish is dropped). Either one stopping for 15 s hands over to
the other, and after falling back the server is not taken again for 60 s. A panel paired before
waits up to 12 s for its server, so it does not start on the companion and switch a moment later.
The hand-over keeps the zone and the track as long as both sources describe the track alike (zone
id, title, artist, album, duration: the net task's track key), which they should, both reading the
server's own fields; then neither the position clock, the cover nor the lyrics start again. Only a
board can confirm it (docs/HARDWARE_TEST.md). While the server plays, the companion is not polled;
once the server stops answering, the companion is asked for its zones every 5 s, so a companion
that went away meanwhile is not fallen back on. A panel updated from a release without
`auto` has its companion written down on first start, so an update never moves it.

**Boards.** `board.h` is the only interface the rest of the firmware sees; each board compiles
its own file, chosen by the environment's `-DBOARD_…` flag: `board_crowpanel7.cpp` (ESP32-S3, RGB
panel fed from bounce buffers, frozen update screen) and `board_p4_mipi.cpp` (ESP32-P4, MIPI-DSI,
shared by the Waveshare 7B and the VIEWE S070; LVGL renders two internal-RAM strips and the PPA
turns each one 180° straight into the framebuffer where the panel is mounted upside down). Adding a
MIPI board is a pin header, not a driver: panel supply rails, reset timing, lane rate, video
timings, the vendor's init table and the orientation are all constants there. Shared by both: `restart.cpp` (clean resets), `white_balance.cpp` (warmth, two
pixels per 32-bit word), `gt911.cpp`. Per-board
constants (`pins_*.h`): resolution, `BOARD_NAME`, the release asset name `BOARD_ASSET`,
`HAS_STATIC_SCREEN`, `DEFAULT_WARMTH`, `OTA_DOWNLOAD_FIRST`. Wi-Fi on the P4 goes through the
on-board ESP32-C6 (esp_hosted, transparent to `WiFi.h`); the firmware carries the C6's matching
firmware and installs it at boot when needed (`src/net/coprocessor.cpp`). On the P4 an update is
received whole into PSRAM before it is written: flash writes stall the SDIO link to the C6.

**Scaling.** Layout code is written on the 800×480 grid: `X()` for horizontal positions and widths,
`Y()` for vertical ones, `S()` for things that keep their proportions (fonts, icons, round
buttons, covers, radii). Identity on the CrowPanel; on 1024×600, ×1.28 / ×1.25 / ×1.25. Fonts are
rendered at run time (tiny_ttf), so a scaled size costs nothing; LVGL's symbol fonts are fixed
sizes, so the P4 build adds Montserrat 18/24/36 for them.

Threads: the **net task** (core 0, next to the Wi-Fi stack) owns every network call and publishes
an immutable `net::Snapshot` under a mutex, with a version counter. **LVGL runs only in `loop()`**
(core 1): `ui::tick()` copies the snapshot when the version moves, then extrapolates the position
every frame. Lyrics are a `shared_ptr<const Lyrics>`, so copying a snapshot never copies them.

### Setup flow

1. No Wi-Fi stored → soft AP `TFT-Panel-XXXX` (WPA2, password generated once per device and printed
   on screen) + captive DNS. The screen shows a `WIFI:` QR code and a QR code to `http://192.168.4.1/`.
2. The page (GET = read only) lists the ten strongest scanned networks as buttons that fill the
   name field (a hidden one is typed); `POST /save` validates and stores Wi-Fi, optional companion
   address and token, then the panel restarts.
   Or on the panel: **Set up on this screen** (also Settings > Wi-Fi > Change) lists the networks and
   takes the password on LVGL's keyboard (`src/app/wifi_screen.cpp`); saving restarts the same way.
   Scans run in the net task (`tickScan`, async): on request, when the portal opens, and every 30 s
   while no phone is on the AP; results go out in `Snapshot::networks`.
   The portal takes port 80 from the update page first (it waits for `webupdate::serving()` to drop).
3. Stored Wi-Fi failing for 60 s → the AP comes back next to the station, so a changed password can be fixed.

### The panel's own page (`src/net/web_update.cpp`)

One `WebServer` on port 80 serves the settings page at `/`, the firmware upload at `/update` and a
framebuffer dump at `/screenshot`. The panel announces it over mDNS as `_http._tcp` with its name,
board, MAC and version in TXT records, so several panels on one network are told apart by something
that never changes.

Writing anything needs the **six digits shown on that panel's screen** (`activeCode()`, five
minutes, also printed on the serial console): on the network is not enough, you have to be in front
of it. A correct code sets a cookie carrying a random token kept in NVS (`settings::webToken()`),
`HttpOnly`, `SameSite=Lax`, a month, so later changes ask nothing; the page's *Forget this browser*,
`forget-wifi` and `erase-all` revoke it, and `/update` ignores it and always asks for a fresh code.
A refusal saves nothing, says what was wrong at the top and beside the button, and keeps what was
typed; a save names what moved. A field the request does not carry is left unchanged, so a partial
form cannot blank a setting. GET only reads: no state changes behind a URL.

### Music library (both boards, `HAS_LIBRARY`)

`src/net/library.cpp` (net task) browses with **`browse` and `load` only**, through the source
(for the companion: `POST /api/roon/browse` and `/browse/load`), always with the panel's own `multi_session_key` (its host name), so its
browse stack in Roon is its own: it never moves the desktop app's or the web player's. Never
`GET /search` or `POST /play-item`: they use Roon's shared default session. Every step on an item
carries `zone_or_output_id` = the followed zone, so actions play there.

- Search: hierarchy `search` opened with `pop_all` + `input`; empty categories ("0 …") hidden.
  Browse: hierarchy `browse` from Roon's root.
- Levels: the panel keeps the shown levels and Roon's current level; an action menu leaves Roon one
  level deeper, popped (`pop_levels`) before the next step. An album behind a single-item level is
  opened at once (Back pops both). Pages of 50 (`offset`), "Show more".
- Actions: an `action_list` item opened with the zone lists Roon's `action`s (sometimes one level
  deeper); running one is `POST /browse {item_key, zone_or_output_id}`.
- Find (the cover view's artist and album lines, `LibOp::Find`): Roon has no "browse by name", so
  the panel searches the name, drills into the `Artists`/`Albums` category and opens the item whose
  title matches exactly (an album also needs the playing artist in its subtitle). Anything else —
  no such category, no match, several — stops there and leaves the results on screen to choose
  from: never open a guess.
- A 502 (stale `item_key`) reopens the hierarchy. Thumbnails (`/api/roon/image/<key>`, the list's
  image for tracks) load one by one while the screen is open, LRU cache of 150 in PSRAM.
- Memory: item text, item lists, the thumbnail cache (keys and picture blocks) and the screen's row
  list live in PSRAM (`src/net/psram_text.h`: `PStr`, `PsramAllocator`). On the S3 every malloc under
  4 KB goes to internal RAM, which Wi-Fi needs: as Arduino Strings, 300 albums with thumbnails took
  the CrowPanel from 60 to 44 KB free; now it stays at ~61 KB (2026-11-13).
- Published as `Snapshot::library` (copy-on-write); `src/app/library_screen.cpp` draws it; UI
  commands go through `net::library(op, index, text)`. Console: `lib search <text> | browse |
  find artist|album [name] | open <n> | back | more | actions <n> | show | ui [close]`
  (`lib action <n>` plays: not while someone listens).

### Play queue (`HAS_QUEUE`)

`src/net/queue.cpp` (net task) reads the followed zone's queue through the source in use
(`Source::queue` / `playFromHere`), only while the screen is open, thumbnails one by one. The
companion is polled: on open, every 5 s and when the followed zone changes
(`src/net/queue_parse.h` turns its body into items). The direct source subscribes
(tft-core-client `followQueue`, at most 20 items in one PSRAM block, given back on close): the
server pushes every change, `Source::queueSerial` says one came, and the screen redraws at once.
Both fill the same items (host test `test/test_queue`), so `src/app/queue_screen.cpp` never knows
which source drew them. A refresh that brings the same `queue_item_id`s keeps the page id, so the
screen does not redraw. All three boards (`HAS_QUEUE` 0 compiles it out). Neither source can
remove, move or clear items: the panel plays from one.

### Zone grouping (`HAS_GROUPING`)

In the zone picker, each row is two lines: the zone's speakers (`ZoneInfo::outputNames`, the
outputs' names for a group, since the server names one "Kitchen + 1"; never scrolling), then its
state as a symbol and its track (scrolling). The actions sit behind the row's "•••"
(`openZoneSheet`, only what applies, `zoneActs`): a choice when more than one applies, then a
question per action (`askZone`) whose green button is the only thing that sends a command.
A zone that is a group (more than one output) offers "Ungroup", and a zone the followed one can
group with offers "Play here too" (a join). Can: every one of its outputs is in
the followed zone's `can_group_with_output_ids`, as the music server says (`ZoneInfo::groupable`,
`net::group::canJoin`). The direct source always has the list; a companion that does not pass it on
(the field is absent from its `GET /zones`) leaves `groupableKnown` false, and then every other
zone is offered and a refusal shows as a "Group failed" message. The command carries zone ids only
(for a join, the followed zone as the picker showed it); the net task reads the outputs from the
zone list as it is when the command runs. The followed zone's outputs go first, because Roon keeps
the first output's queue: what plays goes on in the whole group (`src/net/zone_group.h`, host test
`test/test_zone_group`). Companion: `POST /api/roon/group` / `ungroup`; direct: `group_outputs` /
`ungroup_outputs`.

"Play here" moves the music instead: on every zone but the followed one, while the followed one
plays, is paused or loading (`net::group::canPlayHere`). Roon's `transfer_zone` takes the queue,
the track and the position to that zone and leaves the followed one paused (companion:
`POST /api/roon/transfer {from_zone_id, to_zone_id}`; direct: tft-core-client
`Client::transferZone`). The panel goes with the music: `pick::moved` makes the destination the
followed zone for up to 10 s or until it plays (it is stopped or loading for a moment, and the
zone it left must not win meanwhile), and a pin moves to it. Console: `transfer <zone name>`.
Proved on the Waveshare in direct mode (2026-12-13): both ways between two zones, the position
kept to the second, the pin moved each time.

The queue button and the grouping buttons show when the source in use offers
them (`Capabilities::queueAndGrouping`, `Snapshot::canQueueAndGroup`): both do; none while the
panel still looks for one.

### Following the playback

- Zone (`src/net/zone_pick.h`, host test `test/test_zone_pick`): just after a "Play here", the
  zone the music went to (10 s at most, the pin moving to it); else the pinned one (`zone <id>` on
  the console, or a row of the zone picker); else, when the followed zone was grouped or split
  (its id vanished), the zone now holding its outputs, the pin moving with it if it was pinned —
  looked for during 10 s, because the server may announce the removal and the new zone in two
  messages; else the current zone while it plays or has been paused for less than 5 min (pausing
  to regroup or to choose an album must not send the panel to the room that plays); else the
  first playing zone. Never `POST /active-zone`.
- A zone with nothing loaded still publishes its own outputs and what the server allows on it
  (`publishIdle`): the volume acts on *that* zone, and Play starts it when the server allows. The
  companion's now-playing says nothing for such a zone, so its outputs come from `/zones` and Play
  stays off.
- `now-playing` every 300 ms. Roon gives whole seconds; `src/net/position_clock.h` turns each sample
  into a window for the offset between the local clock and the true position (`[seek, seek + 1 s)`,
  widened by half the round trip) and intersects the windows: it converges on the instant each
  second ticks over (simulated: ~10 ms mean error, ~40 ms worst; a plain "seek + clamp" lagged
  ~300 ms). An empty intersection = a seek: start over.
- Each line is shown `lead` ms before its timestamp (default 250, `lead <ms>` on the console), then
  the per-track `offset_ms` from the companion applies.
- Lyrics fetched on each new track (the call waits while the companion resolves them: 20 s
  timeout); "not found" is retried up to 3 times, once a minute; "no source at all" is asked again
  every minute for as long as the song lasts (one mDNS look, 3 s on the net task), so a companion
  that starts shows words without a track change. Changing the lyrics setting asks again at once.
- Commands (control, volume, zone) go through a FreeRTOS queue to the net task, so a tap never
  blocks the UI: `POST /api/roon/control {action, zone_id}`, `POST /api/roon/volume {output_id,
  how: relative_step, value: ±1}` on every output of the zone, or on one when the command names
  it (a row of the volume popup: `absolute` and `/api/roon/mute` take the row's `output_id`).
  A failure shows in red for 5 s.
- Sleep timer (`src/net/sleep_timer.h`, pure, host-tested): the net task ticks it with the
  zone's state and sends the volumes (absolute, per output, from the levels kept at the first
  fade step) every 2 s over the last 30 s, then `pause`, then the levels back 2.5 s later. Not
  saved: a restart forgets it. The snapshot carries `sleepEndsAtMs` / `sleepWaitsSong` /
  `sleepPausing` / `sleepFromMs` for the header's ring and the timer's page (*+15 min* =
  `extend`); the UI turns the screen off on the rising edge of `sleepPausing`.
- Wake-up (`src/net/wake_alarm.h`, pure, host-tested): the net task checks the local time each
  second, then sets the absolute outputs low, sends `play` and raises them every 2 s for 2 min.
  The usual levels share the sleep timer's flash slot (`sleep_levels`), so a restart mid-rise
  puts them back once the zone is quiet.
- Cover (`src/app/cover.*`, built by its own task as soon as the track changes, in parallel with
  the lyrics; a request superseded by a newer track is dropped): one `GET /api/roon/image/<key>?w=384&h=384`
  (20–90 KB; the companion fits it, so a non-square cover comes back e.g. 384×350), decoded by
  TJpgDec into the cover view's picture. An area-average copy ≤ 56 px gives the thumbnail left of
  the title and, unless `backdrop off`, the backdrop: 2 box-blur passes, bilinear scale to cover
  800×480, darkened to ~35 %, ordered dither to RGB565. ~1–1.5 s in the net task; ~300 KB + 768 KB
  PSRAM. If the big JPEG cannot be decoded (progressive), the 56 px one still gives thumbnail and backdrop.
- Two views, switched by a horizontal swipe that wraps around (left = next, right = previous),
  instantly — a full-screen frame costs ~130 ms, an animated wipe would get 3–4 frames. Lyrics view;
  cover view (384 px cover, title 44 px, artist 30 px, album, current lyric line, progress). Two dots
  at the top show the page. A track without lyrics shows the cover view; as soon as lyrics are
  found (a retry or the next track) the saved view comes back. A swipe on a track with lyrics is
  saved in NVS (`view lyrics|cover` on the console); on a track without lyrics it only holds for
  that track while it has none, so the panel never stays stuck on covers. No track → lyrics view
  (it carries the status message). `lv_indev_wait_release` after a swipe: the finger's
  release never clicks the screen or a button it started on.
- Header: the TextFromTrack mark (same drawing and colours as the companion's app icon and web
  top bar; `tools/tft_icon.py` → `src/app/tft_icon.c`, 24 px RGB565A8) before the zone name.
- Long texts (title, artist, status, zone button, zone list, idle-clock track) bounce-scroll
  slowly (LVGL `LONG_MODE_SCROLL`, ~35 px/s) instead of ending in "…". In the cover view a text
  that fits its 2 lines wraps, a longer one goes on one scrolling line. Lyric lines are not
  scrolled (a moving line while singing would distract).
- Lyrics slide up when the next line comes (320 ms ease-out, `scroll on|off`): the rows sit in a
  box translated inside a fixed, clipping stage; the incoming last line fades in. Seeks, track
  changes and going back jump.
- Screen sleep (UI, not board): without playback for 1 min the backlight fades to 12 %, after
  `sleep <min>` (default 10, `off` = never) it goes off — never during setup, an update, the
  wake-up's ring or `demo`, and never off when there is no touch to wake it. A menu or popup left
  open (settings, zones, library, queue, volume, sleep timer, wake-up…) closes by itself after
  2 min without a touch, so it no longer keeps the screen lit. A touch wakes it; the touch that wakes
  a dark screen is swallowed at the input device (`lv_indev_stop_processing`) so it presses nothing.
- Idle clock: SNTP (`pool.ntp.org`) starts once Wi-Fi is up; the time zone is a POSIX TZ string
  applied by the UI (`settingsui::applyTz`). While the screen is dimmed and nothing plays, a
  128 px clock with the date (and the paused track) covers the screen, redrawn once a minute.
- Settings screen (`src/app/settings_screen.*`, gear button in the controls bar): brightness,
  screen-off delay, lyrics lead, backdrop / scroll / clock switches, time zone, zone, forget
  Wi-Fi, firmware version + check/install, about (IP, companion, free RAM). Every change is saved
  to NVS at once; the screen talks back to the main UI through `settingsui::Hooks`.
- Firmware updates (`src/net/ota.*`, net task): 30 s after boot and every 24 h, HTTPS GET of
  GitHub's `releases/latest` (built-in CA bundle, TLS in PSRAM). A newer `vX.Y.Z` tag with
  assets `tft-panel-<tag>.bin` + `.sha256` shows a header badge; a tap opens a confirmation,
  then the image streams into the other app slot while it is hashed (up to 3 attempts on a
  transport error, the update screen frozen in internal RAM meanwhile), and only a matching
  SHA-256 is committed. The new image boots "pending verify": it is confirmed as
  soon as a server answers, or failing that once the panel has simply held its Wi-Fi link for
  90 s, otherwise after 3 min the bootloader goes back to the previous one. The image has to
  prove *itself*; making it wait for someone else's server meant a panel whose companion had
  gone away installed every update and rolled it back three minutes later, for ever — and that
  is the panel most in need of one. Console: `ota check|install`.
- Local upload page (`src/net/web_update.*`): `http://tft-panel-xxxx.local/update` in station mode
  (not while the setup portal owns port 80). Opening it shows a 6-digit code on the panel for
  5 min; the upload must carry it (`?code=`), else 403 before anything is written, and a wrong
  code is burned on the spot. From the first accepted byte the panel shows the same full-screen
  update picture as a download and counts up (`ota::uploadStarted/Progress/Writing/Failed`), the
  code leaving the screen as it does; every refusal goes through one function so the picture is
  always taken away again, and the panel states the reason while the browser keeps the detail.
  Same pending-verify rollback as a GitHub update.
- Every failure becomes the status line (401 → token needed, 503 → Roon Core not connected, transport
  errors by name). A discovered companion is dropped after 6 failures in a row and looked up again.

## Key technical choices

- **PlatformIO + pioarduino** (Arduino-ESP32 3.3.12 on ESP-IDF 5.5), pinned in `platformio.ini`.
  The official PlatformIO platform is stuck on Arduino 2.x / IDF 4.4. Native toolchain on the dev
  Mac: Docker on macOS has no USB passthrough, so it cannot flash or read the serial port.
- **`esp_lcd` RGB panel directly, not LovyanGFX**: IDF 5's bounce buffers keep the RGB DMA reading
  internal SRAM, which avoids the image drifting when Wi-Fi or flash access loads PSRAM.
- **LVGL 9.6**, partial rendering into one 48-line internal-RAM strip, copied into a single PSRAM
  framebuffer. The flush is a synchronous CPU copy, so a second strip bought nothing; one strip of
  twice the height halves the passes over the text. Double framebuffer + vsync swap remains the
  step if tearing shows.
- **Framework rebuilt with 64-byte data cache lines** (`custom_sdkconfig` in `platformio.ini`,
  pioarduino hybrid compile): twice the PSRAM burst per cache miss. Measured on a lyrics slide
  (760×340 px over the backdrop): 110 → 88 ms per frame, flush 30 → 20 ms. The rest is PSRAM
  bandwidth shared with the RGB scan-out (~25 MB/s): ~11 fps for full-stage animations.
- **Partition table is final** (`partitions.csv`): two 1984 KB app slots for OTA with rollback,
  64 KB coredump, no filesystem. OTA can never change it; a new layout means a USB flash for
  every user, so it was fixed before the first release.
- **Firmware version** from `git describe` (`tools/version.py` writes `src/generated/version.cpp`,
  not in git; only that file recompiles). Releases are tags `vX.Y.Z`; an untagged build is
  `v0.0.0-g<sha>`.
- **TLS buffers in PSRAM** (`CONFIG_MBEDTLS_EXTERNAL_MEM_ALLOC`) and the common CA subset, for the
  HTTPS update check without eating the internal RAM Wi-Fi needs.
- **Own minimal GT911 / PCA9557 drivers** (~100 lines) instead of Elecrow's bundled libraries.
- PCLK starts at 16 MHz (≈ 33 fps); Elecrow runs 15–24 MHz.
- **Fonts: Noto Sans TTF rendered at run time by LVGL `tiny_ttf`**, not `lv_font_conv` bitmaps.
  Two weights subset to Latin + Latin Extended-A + typographic punctuation weigh 23 KB each, against
  ~220 KB of bitmaps for four fixed sizes, and any size stays possible. Glyphs are cached (256 per
  font). Built by `tools/fonts/build_fonts.sh` (pinned google/fonts commit and fonttools), embedded
  with `board_build.embed_files`. Montserrat stays as the fallback for LVGL symbols, and for nothing
  else: `src/app/symbol_fonts/` keeps only the symbols of `tools/fonts/symbols.txt` from LVGL's own
  font files, byte for byte (the same script, pinned LVGL commit), which saves ~60 KB of the
  CrowPanel's OTA slot. A build that uses a symbol not listed fails (`tools/fonts/check_symbols.py`).
  CJK can later come from the microSD card the same way.
- **Languages: English and French in one table** (`src/app/i18n_strings.inc`, shaped after batch 4
  of PR #2). `X(id, en, fr)` rows are screen texts, read with `tr(Str::Id)` or, with arguments,
  `i18n::fmt(Str::Id, ...)`; `P(id, en, fr)` rows fill the web pages, whose templates name them as
  `%Id%` (`I18N_PAGE`). The language is kept in NVS (`lang`) and read once at boot: changing it
  (Settings → *Language*, console `lang en|fr`) restarts the panel, so no screen is rebuilt live.
  The setup portal and the panel's page follow the panel. Logs, the serial console and its replies
  stay English (`status` quotes the screen's status line as shown); so do the names the music server gives (Roon's *Play Now*, *Albums*) and error
  details a server sends back.
  The CrowPanel builds without French (`-DI18N_NO_FR`): `tr()` is then `constexpr` and every call
  folds to its English literal, page templates are filled at compile time, and the table itself is
  not linked. That holds only while each call names its id: write `c ? tr(A) : tr(B)` and
  `i18n::format(c ? tr(A) : tr(B), ...)`, never `tr(c ? A : B)` or an id kept in a variable — one
  such call indexes the table at run time and links all of it (~4 KB, measured). French typography
  is checked by `test/test_i18n`: no-break space before `? ! : ;`, `%` and inside `« »`, `’` not
  `'`, `…` not `...`, the same printf conversions and line count in both columns. Latin Extended-A
  in the fonts already covers French; a third Latin language is one more column.
- **ArduinoJson 7.4.2** for the companion's JSON.
- **Memory**: internal RAM is kept for the Wi-Fi/lwIP stack and the two LVGL draw strips. LVGL
  (objects, texts, glyph caches) uses a PSRAM allocator (`LV_STDLIB_CUSTOM`,
  `src/board/lv_mem_psram.c`); ArduinoJson documents use a PSRAM allocator and parse straight from the
  socket (HTTP/1.0, no body `String`).
- 4 MB flash: `min_spiffs.csv` = two 1.9 MB OTA slots. Image: 752 KB at phase 0, **1.66 MB (85 %)
  with Wi-Fi, HTTP, web server and mDNS**. Next cuts if needed: log level, the web server (Improv
  serial instead), or a single-slot layout with OTA from the companion.
