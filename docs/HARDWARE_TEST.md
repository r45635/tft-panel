# Hardware test

What a maintainer runs on each board to validate a change. Much of the firmware can be checked
without a board, but colours, touch, Wi-Fi, timing on a real song, render speed and updates can
only be proved on the screen itself. Run the core steps
on every board, then the section of each change being released, and paste the results block
(end of this page) into the pull request.

Expected numbers below come from the bring-up logs, with their date and source. They are what one
board did once, not guarantees: a different value is a finding worth reporting, not a failure by
itself.

## The three boards

| | CrowPanel 7" V3.0 | Waveshare P4 7B | VIEWE P4 7" S070 |
|---|---|---|---|
| Env | `crowpanel7` | `waveshare-p4-7b` | `p4-s070-wba` |
| Port | `/dev/cu.usbserial-*` (CH340) | `/dev/cu.usbmodem*` (native USB) | `/dev/cu.usbserial-*` (CH340) |
| Flash speed | 460800 | 921600 | 230400 |
| Screen (`res=` at boot) | 800x480 | 1024x600 | 1024x600 |
| Board name at boot | `Elecrow CrowPanel 7" V3.0` | `Waveshare ESP32-P4 7B` | `VIEWE ESP32-P4 7in` |
| Update screen | frozen picture, live bar | live | live |

The console is 115200 baud on all three (`pio device monitor -e <env>`, type `help`). Open the
console of any of them with `--dtr 1 --rts 0`: that is the one open that leaves all three running.
Every other combination resets the Waveshare, and both lines deasserted resets the two CH340 boards
too — measured 2026-11-19, correcting what this file said about the VIEWE (docs/HARDWARE.md).

## Core steps (every board)

1. **Backup**, first time on a board only: `tools/backup-firmware.py --port <port>`. It names the
   board from its chip and flash size and verifies the copy. A board it does not name is not one
   of the three: stop there. Both CH340 boards are read in 512 KB pieces, up to 3 attempts each,
   because their adapters drop bytes on a long read: a single 4 MB read of the CrowPanel died at
   ~28 % (2026-11-18), and in pieces two of the eight needed a retry. The backup restarts the board, so never run it in the
   3 minutes after an update (the update would roll back). `--restore <file>` prints the command
   at the board's own flash speed, read from the file's name.
2. **Flash**: `pio run -e <env> -t upload --upload-port <port>`. The boot log shows
   `[tft-panel] boot, firmware <version>, board <board name>`, then
   `[tft-panel] psram=… touch=1 … res=<screen>`. `status` never prints `WRONG BOARD`. P4 boards
   also print `[c6] Wi-Fi chip firmware …, up to date`; on a factory Wi-Fi chip they first print
   `[c6] updating the Wi-Fi chip …` (~40 s, Waveshare, 2026-11-11, docs/HARDWARE.md).
3. **Colour bars**: console `bringup`. Bars read R, G, B, W, K from left to right, the gradient
   below them has no bands, the title is upright. `restart` leaves the screen. 🪤 This step cannot
   be done remotely: `bringup` prints nothing on the console and draws *below* the application, so
   `GET /screenshot` keeps returning the normal interface while the bars are on the glass. Someone
   working over Wi-Fi gets no signal at all, not even that the command ran.
4. **Touch at the four corners**, still on `bringup`: the dot sits under the finger in each corner,
   and the on-screen `touch: x=… y=…` reads near `0,0` top left and near the screen size bottom
   right. No axis mirrored. 🪤 Worth knowing what this step is and is not for: a mirrored axis
   cannot survive normal use of the panel — buttons would not answer under the finger and the seek
   bar could not be dragged — so on a board already in daily use, that part is proved. What the
   step actually adds is the calibration at the edges, where a few pixels of error never show up in
   use. Don't hold a release open on it for a board that has been in service for days.
5. **Wi-Fi to the Internet**: join from the setup screen's QR codes (or `wifi <ssid> <password>`).
   `status` shows an `ip=` and a `dns=`. `ota check` prints `[ota] latest release …, running …`,
   which needs DNS and TLS to GitHub: a LAN-only link fails here (the Waveshare's factory Wi-Fi
   chip did exactly that, docs/HARDWARE.md).
6. **Companion mode**, with the TextFromTrack companion running: `source companion` (restarts).
   `status` shows `source=companion`, the zone playing, `lyrics status=… synced=1` on a song with
   synced lyrics.
7. **Direct mode**: `source direct` (restarts), then enable *TFT Panel* in Roon → Settings →
   Extensions. `status` shows `source=direct` and the zone playing; the panel's controls act on
   that zone. Go back with `source companion`.
   **HEOS mode** (every board, a Denon or Marantz HEOS player on the network): `source heos`
   (restarts). `status` shows `source=heos player=<name>`; the players are the zones. Play
   Spotify Connect, AirPlay or a radio into the player from a phone: the track shows within a few
   seconds, the position moves with the player's progress events, lyrics come from the ladder;
   play/pause/next/previous and the volume act on the player; the hi-fi power feature finds the
   player by its own name. Pause from the phone and from the panel: the state follows both ways.
   Proved on the Waveshare 2026-12-14 (evening, someone listening, so read-only): connected to
   the first player answering mDNS, 5 players listed, the playing one followed, track + cover
   (the player's own album-art server) + 82 synced lines from the companion within 3 s, the
   position from the 5 s progress events (clock window ~1.2 s). Still to prove on a board: the
   transport and volume buttons, pause/resume from the phone, a Spotify Connect stream (https
   cover), the VIEWE, and the CrowPanel's flash cost. A player in network standby carries the
   socket as well as an awake one (DNP-2000NE, ACT power OFF, 2026-12-15: every player's state,
   track and volume, and the others' progress events). On a track change, `[net] track:` must
   print once, with the new title: a line with the old title and the new length means the
   player's progress outran its title (fixed 2026-12-15, CrowPanel).
   CrowPanel, 2026-12-15, auto: follows the hi-fi, synced lyrics, both sides in `zones`; internal
   RAM 45-49 KB free (low water 33 KB, was ~51 KB before HEOS); a Spotify cover (640 px, https)
   took 5-7 s there against ~1.3 s on the Waveshare, so the CrowPanel asks Spotify's CDN for the
   300 px one (`heos::spotifyCover300`): 3.7-4.2 s, most of it the HTTPS connection; drawn sharp,
   a little smaller than a server's cover (300 against ~375 px). On a track change, `[net]
   track:` prints once: both orders of the player's two events were seen, and both are held.
   **Auto with a hi-fi** (every board): `source auto`. While the server plays, `status` says
   `source=auto in use=<server>`; pause the server and play Spotify Connect into the player:
   within ~5 s the console says `[net] auto: playing through the hi-fi`, the track shows, and
   `status` names the player. Press play on the server again: back to it at once. Pause Spotify
   instead: the panel stays on the hi-fi for a minute, then goes back to the server.
   Proved on the Waveshare 2026-12-15 (Spotify Connect into a Denon Home 150, Roon paused on the
   same zone): the hand-over at boot and while running, the Spotify cover over https (639x640,
   which the decoder refused until its limit went from 512 to 1024 px), 24 synced lines from the
   companion, `control next|pause|play` and `volume +` acting on the player (3 → 6 %). A pinned
   server zone logs "pinned zone not found" once while the hi-fi is followed: expected. Still to
   see: the way back once the server plays again, and the minute after Spotify stops (both seen
   the same morning: Roon playing took the panel back at once, Spotify stopped handed it back
   after the minute).
   **Both sides in the zone list** (auto, a player and the server both known): `zones`
   lists *Music server* and *Other sources: Spotify, AirPlay, TV...*, each player with what it
   plays from (`- Spotify`, `- TV / input`), the inputs last. While the hi-fi plays, `zone pick <server
   zone>` (or a tap on that row) moves the panel to the server and it stays there while the
   hi-fi plays on; `zone pick <player>` moves it back and it stays while the server plays. The
   server's pinned zone is still pinned afterwards. Proved on the Waveshare 2026-12-15 (both
   ways, 20 s each, the hi-fi playing throughout); the taps on the glass not yet.
   **The TV and the server's own stream** (a HEOS soundbar on its HDMI input, the music server
   playing to another HEOS player): with *Follow the TV on the hi-fi* off (the default), pause
   the server: the panel stays on it with the TV on, and the player that carries the server's
   stream is not under *Other sources*. `hifi inputs on`: the soundbar is followed within ~5 s;
   `hifi inputs off`: back to the server after the minute. Waveshare and CrowPanel 2026-12-15:
   the TV ignored and the server's own player gone from the list, the Roon zone kept (it used to
   stop: a play sent to the player cannot restart Roon's stream). The switch with the server
   paused not yet seen.
8. **Lyrics timing**: on a song with synced lyrics, each line lights up as the singer starts it.
   `status` prints `lead=250` unless it was changed (the default, src/net/settings.h) and a
   🪤 `clock window` is **not a board characteristic and a single reading means nothing**. It is
   the width of `PositionClock`'s uncertainty window (`uncertaintyMs()`): each sample bounds the
   offset, successive samples intersect, so the window only narrows — and any track change, seek
   or stall empties the intersection and starts it over, printing `-1` until the first sample.
   Read at an arbitrary moment it mostly says how long the clock has been converging. On one
   CrowPanel in direct mode, two minutes apart: `-1`, `-1`, 1, 15, 30 ms, and 120 ms earlier the
   same evening. So let one track play for a while and read it repeatedly; report the settled
   value, not the first number the console gives you, and do not compare one board's reading with
   another's. (docs/ROADMAP.md quotes ~36 ms for companion mode and ~7 ms for direct; the 7 ms came
   from the tft-core-client proof of concept on a bare board, not from the panel firmware.)
   🪤 If lines are early or late, first play **several different songs**. A consistent offset across
   all of them is the panel's, and `lead <ms>` is the fix: report the value. An offset on one song
   is in its lyrics file, and `lead` is the wrong lever — it is a single global correction, so
   tuning it for one track writes that track's error into every other. The per-track offset
   (companion, `/api/lyrics/offset`) is what that case needs.
9. **Render speed**: after a restart, with `scroll on` (the default), let three lyric lines
   slide. Only those first three print a line:
   `[ui] scroll: <steps> steps in <ms> ms, <n> refreshes <ms> ms, <n> flushes <ms> ms`. A slide
   lasts 400 ms (`SCROLL_MS`, src/app/ui.cpp). Reference:
   🪤 **The backdrop decides these numbers, so say which state you measured in.** Shortly after a
   restart, before the cover and its blurred backdrop are drawn, every board reports ~21 steps with
   refreshes around 100 ms and a flush near free; once the backdrop is up the step count falls and
   the refresh cost rises by three to four times. Only the second is the state a panel spends its
   life in, so measure there: let the cover appear first.
   All three measured 2026-11-18 on a real song in direct mode, backdrop up, replacing figures that
   were derived rather than measured:
   - CrowPanel: 12-16 steps in 413-445 ms, 49-56 flushes in 11-15 ms (~0.25 ms each). The old entry
     said 4-5 steps per slide, derived from a 2026-11-12 full-frame timing and wrong by three times;
   - Waveshare: 8-9 steps in 402-441 ms, 91-103 flushes in 78-93 ms (~0.9 ms each). The 2026-11-12
     reference said ~1.3 ms per 48-line strip, so flushing got faster, not slower;
   - VIEWE: 8-9 steps in 451-453 ms, 104-107 flushes in 93 ms (~0.9 ms each) — the same as the
     Waveshare, which is what two boards sharing the P4 display path should give.

   By eye: no flickering dots around the lyrics, no image shift.
10. **Update**: build the image under test (`pio run -e <env>`), compute
    `shasum -a 256 .pio/build/<env>/firmware.bin`, and upload it from
    `http://tft-panel-xxxx.local/update` with the 6-digit code and the sha256. Keep the console
    open from before the upload: the CH340 boards' port survives the restart; the Waveshare's
    disappears, reopen it with `--dtr 1 --rts 0`. Expect
    `[ota] first boot of <version>: rollback in 3 min unless it holds Wi-Fi for 90 s`, then
    `[ota] <version> confirmed working, rollback cancelled`. Display and touch work afterwards.
    Known, not a finding: on the Waveshare the update screen's background turns turquoise during an
    upload (left as it is on 2026-11-15, docs/HARDWARE.md).
11. **Rollback**, right after step 10: put `#define OTA_TEST_NEVER_HEALTHY 1` at the top of
    `src/net/ota.cpp` (the environment variable does not reach it, docs/RELEASING.md), build with
    a version you can tell apart, `TFT_FW_VERSION=v0.0.0-rollback pio run -e <env>`, upload it as in
    step 10, then remove the line. After 90 s the log claims `…the Wi-Fi link has held for 90 s: the
    image works`: expected, the test build ignores it. At 3 minutes: `[ota] new firmware never got
    healthy: restarting into the previous one`, and the boot line shows step 10's version again,
    without a `first boot` line.

    Open the console before the upload and keep it open through the three minutes after. Opened
    with `--dtr 1 --rts 0` it leaves any of the three boards running (docs/HARDWARE.md) — the VIEWE
    was wrongly believed to reset on every open until 2026-11-19 — but no one has yet opened a port
    during a pending-verify window, so don't make this step the first time.

## Changes in this release

Each change that needs the board adds a heading here with its steps when it lands (docs/ROADMAP.md).

### A refused token or a spent quota says so, and waits for the next song

Any board, direct mode, **no companion on the network** (a companion found always wins the
ladder, so stop it or test on another network). On the Mac, a server that refuses every request:
`python3 -c "import http.server as h;C=type('C',(h.BaseHTTPRequestHandler,),{'do_GET':lambda s:(s.send_response(int(s.path.split('code=')[-1][:3]) if 'code=' in s.path else 401),s.end_headers())});h.HTTPServer(('',8099),C).serve_forever()"`
(it answers 401 by default). Console: `lyrics http://<mac IP>:8099`, `lyrics-token x`, play a song.
1. The screen says *Lyrics unavailable: token refused - check the lyrics token on this panel's page*.
2. Wait three minutes on the same song: the Mac logs **one** request, not four (no retries).
3. Next song: one new request (it asks again per song).
4. Change the server's default to 429 and 403 (edit `401` in the one-liner), restart it, next song:
   *daily lyrics limit reached* / *token not allowed lyrics - check your account*, one request each.
5. Change it to 503: *HTTP 503*, and the Mac logs the usual retries (up to 3, a minute apart).
Then `lyrics auto` (or your mirror) and `lyrics-token none`.

### Scrub on the progress bar

Play a track longer than a minute in a zone that can seek (Roon: any local file or stream with a
position). Do this once with `source companion`, once with `source direct`; the CrowPanel and one P4
are enough.

1. Tap the bar at about the middle, on the lyrics view then on the cover view. Playback jumps there
   and the elapsed time shows the new position at once, not a second later. Lyrics follow.
2. Tap about 3 mm above and below the bar line (the touch area is 22 px each side at 800x480,
   bigger than the 4 px drawing). It still seeks. Tap 10 mm above it: no seek.
3. Drag along the bar without lifting: the bar and the elapsed time follow the finger, nothing
   changes in Roon yet. Lift: Roon seeks to that point. Drag past either end: start or end of track.
4. A slow drag held for over a second on the lyrics view does not open the lyrics-offset popup.
   A horizontal drag that starts on the bar does not switch views. A swipe elsewhere still does.
   Run this step on all three boards: a drag that starts where the popup opens is the check still
   open in docs/ROADMAP.md.
5. Pause, then tap the bar: it seeks and stays paused. Stop playback: touching the bar does nothing.
6. A zone that cannot seek (some streams): touching the bar does nothing, no error.
7. Watch for a one-second jump back right after a seek in `companion` mode: its poll can answer
   with the old position before Roon applied the seek, or a poll already on its way when the finger
   lifts can. Note it if seen and how often.
8. Note `[net] ... Seek` lines in the console if a seek fails (toast on screen too).

### First run finds the companion or the server

Only a network can prove this: the choice is host-tested (`pio test -e native`, test_source_choice),
the discovery and the hand-over are not. Start each case with `erase-all`, then
`wifi <ssid> <password>`; `status` prints `source=auto` and an `auto:` line once something is found.
The console logs `[net] auto: playing through the server|companion` at each hand-over.

1. **Nothing running** (companion stopped, music server unreachable): the screen says *Looking for
   your music server, or a TextFromTrack companion, on this Wi-Fi...* and stays on it.
2. **Companion only** (server stopped): music and lyrics play within seconds, with no wait.
   Settings → *Music from* says *Found a TextFromTrack companion: music and lyrics come from it.*
3. **Music server only** (companion stopped): *Found the music server "…". One step left: in its
   Settings > Extensions, enable "TFT Panel xxxx"*, in grey, not red. Enable it: the zone plays.
4. **Both, never paired**: music starts through the companion at once. Top right, in grey, for
   20 s and once only, while the page dots step aside: *Playing through the TextFromTrack companion. To play straight from your
   music server, enable "TFT Panel xxxx" in its Settings > Extensions.* Leave it 5 min: nothing else
   appears. Then enable the panel in Roon while a song with lyrics plays, and watch the screen:
   the track does not restart, the lyrics stay, the cover does not go blank, and the time does not
   jump by more than a second. `[net] auto: playing through the server` in the console.
5. **Both, paired before**: `restart`. The panel goes straight to the server (no companion first);
   `status` shows the `auto:` line *music from the server, lyrics from the companion*.
6. **Server lost**: with case 5 playing, cut the panel off from the Core only, so the companion
   still reaches it (a firewall rule on the Core's machine for the panel's IP; stopping the Core
   would silence the companion too). About 15 s later music goes on through the companion
   (`[net] auto: playing through the companion`). Lift the rule at once: the panel stays on the companion for a minute, then moves back to the server,
   once, without restarting the track.
7. **Companion gone, then the server**: with case 5 playing, stop the companion, then cut the panel
   off from the Core as in case 6. The panel does not move to the companion: it shows the
   server's own error until the Core is reachable again.
8. **Memory, both clients alive**: in case 4 before enabling the panel (companion playing, the
   server's pairing waiting behind it), after 10 min type `status`. Report the `heap int … KB
   (min …)` figures; the CrowPanel's minimum must stay above 30 KB.
9. **A choice made by hand stays**: `source companion` with both running: after the restart
   `status` shows `source=companion`, no `auto:` line, and no hint. `source auto` gives case 5 again.
10. **An updated panel keeps its source**: flash the previous release, set Wi-Fi, leave the
   source untouched, then update to this one. `status` shows `source=companion`, not `auto`.

### Queue and zone grouping

All three boards, once with `source companion` and once with `source direct`: a zone with an album
playing and more tracks queued, and at least two other zones.

1. Tap the screen, then the note button in the controls bar. The Queue screen lists the playing
   track under *Now playing* and the rest under *Up next*, in the order the Roon app shows,
   thumbnails filling in. In direct mode it appears within a second; in companion mode within 8 s.
2. Tap the third *Up next* row. Within ~2 s the zone plays that track, *Playing <title>* shows, and
   the list moves on. Nothing changes on any other zone.
3. Leave the screen open and skip a track from the Roon app: direct mode follows at once, companion
   mode within ~5 s.
4. Close the queue. In direct mode the console shows no more queue traffic (`[queue]` lines stop).
5. Open the zone picker. Every zone the followed one can play with offers *Play here too* in its
   *•••* box;
   in direct mode, a zone the Roon app will not let you group with it (another kind of device, if
   you have one) shows none. In companion mode the same, if the companion passes the server's
   `can_group_with_output_ids` on; if it does not, every other zone shows it and a refusal reads
   *Group failed*.
6. *Play here too* on one: within ~2 s both zones play the followed zone's track, and the zone button
   shows the group's name. Open the picker again: the group's box offers *Ungroup*. Tap it: the zones
   split, the followed one plays on.
7. With the group of two: tap the bar's number. The popup lists both outputs with their own
   values; move one slider: only that output changes (the other panel's `status` prints both
   `outputs`); its mute button mutes it alone and the bar reads *muted* only if it is the
   followed one; the bar's − steps both by one, each in its own unit; the number stays the
   followed output's.
8. CrowPanel: after 10 min with the queue open in direct mode, `status` reports `heap int … (min …)`:
   the minimum stays above 30 KB.

### Sleep timer

Any board, a zone playing with a volume the panel can set (an output with `number` or `db`).

1. Console `timer 1 now`. `status` says `sleep timer: pause in 1 min`; the zone name in the
   header's right side shows a ring with *1* in it, its arc nearly full. About 30 s later the volume starts to drop, in steps every
   2 s (the number in the controls bar goes down); at the minute the zone pauses, and 2-3 s later
   the volume is back where it was, the ring gone, `[sleep] volume put back, timer over`. The
   screen goes off with the pause (`[ui] sleep timer: the screen goes off with the music`, then
   `[ui] screen off`) even with *Screen off* set to never; a touch wakes it and it stays on.
2. `timer 1 song` on a song with more than a minute left: at the minute `status` says `time is
   up, pausing after this song`, the header *pause after this song*; the music plays on; 30 s
   before the song's end the volume eases down; the zone pauses as the next song begins; the
   volume comes back.
3. `timer 1 now` then `timer off` during the fade: the volume comes back at once.
4. The page: a hold on the play/pause button opens it without toggling playback; so do the faint
   ring at the top right while the controls are up, and *Open* on the Settings row. A tap on *30*
   starts a timer (the ring reads 30, the page *Pause in 30 min.*), *Stop* ends it, the switch
   follows *Let the song finish first* and changes the running timer too.
5. `timer 1 now` on a paused zone: at the minute the timer simply ends (no pause sent, no fade,
   the screen stays as it is).
6. `timer 1 now`, then *+15 min* on the page during the fade: the volume comes back at once, the
   ring reads 15, `[sleep] 15 min more: pause in 15 min`. `timer +15` from the console does the
   same. Once the pause went out the page shows a pause sign and no *+15 min*.
7. *No light* on, a timer running: 10 s after the last touch the screen goes off (`[ui] no light: the
   screen stays black until a touch`, `[ui] screen off`), even with the music playing; a touch
   lights it, and 10 s later it is off again. While black, `timer off` (or the timer's end, or
   playback starting) leaves it black: only a touch lights it, and then the usual rules are back.
   The switch survives a restart.
8. `timer 1 now` while playing at a low volume: at the pause the levels go back and `[sleep]
   volumes checked: back where they were` follows 3 s later; `status` before and after: the same
   values. Then a restart during the fade (`restart` 40 s after `timer 1 now`): at boot `[sleep]
   1 volume(s) to put back from before the restart`, and once the zone is paused `[sleep] putting
   back the volumes from before the restart`.
9. Tap *30* on the page, *Stop*, close it; with the controls up, hold the faint ring: the timer
   starts at 30 min (`[ui] sleep timer: 30 min again`), the page opens with *30* outlined.
11. Wake-up (a zone with music in its queue, nobody minding): `wake <in 2 minutes> daily`; at the
   minute `[wake] "<output>": 0.0 to <wake level> (usual <level>)` then `[wake] time to wake up:
   playing, the volume rising to the wake level over 60 s`, the
   volume climbs from silence, `[wake] at the wake level` a minute later, then `[wake] the volume
   is at its wake level` 2 min after that; `status` shows the level it had. Again with a pause
   during the rise: `[wake] the zone stopped: the volume back to its usual level`; again with a
   volume step during the rise (or in the 2 min after it): `[wake] "<output>" wake level now <v>`
   and `kept for the next wake-ups`. Then turn the zone up, play and pause, ring again: it climbs
   to the level set by hand, not the louder one. `wake level` lists them, `wake level reset`
   forgets them. A new time set the same day after a ring rings too. (VIEWE, 2026-12-09: passed.)
   A zone already playing at the minute: `the zone already plays, left as it is`. The *Good
   morning* banner shows while it rings: *Stop* pauses, and 2.5 s later the usual volume is back
   (`[wake] the volume back to its usual level for the next play`). With the panel pinned to
   another zone: `[wake] following "<zone>" to wake up there`, and once over the panel follows the
   zone it followed before. `wake skip`, then the minute passes: `skipped this once`, the next day
   rings. `wake music <a playlist's name>`: at the ring `[lib] wake-up: Play Now "<it>" in
   Playlists`; with a name that matches nothing, a red line and what the zone had. The sunrise:
   `wake <in 6 minutes>`: at once `[ui] sunrise begins`, the clock face, warm, getting brighter
   every few seconds (a black *No light* screen too); `wake off` before the minute: `[ui] sunrise
   over`. `wake off`.
   **Wake-up radio** (a HEOS player, `auto`, nobody minding the sound): first from the Mac,
   `heos://browse/play_stream?pid=<player>&url=<an http MP3 radio>` on port 1255 plays it, and
   `player/get_now_playing_media` says what it shows; stop it. Then `wake radio <that url>`, the
   wake-up's zone a player under *Other sources*, `wake now`: `[wake] following the player ...`,
   the player switched on if in standby, `[heos] radio on <player>: playing`, the volume rising.
   **Backup**: the zone a music server zone with its player linked (`hifi link <zone> = <player>`),
   the server made unreachable (`server <a dead address>`, restarts), `wake now`: `[wake] zone not
   found, the radio on <player> instead`, then as above; `server auto` after. Again with the zone
   paused and its queue empty or `wake music <nothing that matches>`: after 10 s `the zone stayed
   silent, the radio on ...`. Paused by hand during the rise: no radio.
   Run on the Waveshare, 2026-12-16, v0.1.41: the wake-up on the followed DH150-R (a Denon Home
   150, stopped), FIP's `http://icecast.radiofrance.fr/fip-midfi.mp3`. As released it gave up after
   20 s, `the zone did not answer`: a stopped HEOS player was published with no output, and the
   wake-up waits for the outputs of its zone. With the fix (the stopped player's volume published
   with its idle state): `[wake] "DH150-R": 0.0 to 10.0`, `[heos] radio on DH150-R: playing`, the
   volume at 10 after 60 s (`player/get_volume` agrees, `state=play`), `wake stop` pauses it and
   leaves the volume at 10. The player shows "Url Stream" for title, album and artist (a lyrics
   lookup goes out for it, and finds nothing). The Denon Home answers `GetDevicePowerState` with a
   500: no switch-on is tried, none was needed. The backup is not run yet (it needs the zone's
   player linked: `hifi link Denon 150 R = DH150-R`).
10. *Night screen* *From 22:00* (or `night <this hour>`): within a second `[ui] night screen on:
   dimmer and warmer`, the screen dims to 25 % and warms; `night off` brings it back.

### Sleep timer dial

Any board, on the sleep timer's page, a zone playing with the sound low (or paused: then the
timer simply ends at its time).

1. Drag the big ring clockwise from the top: the knob and the number follow the finger in 5-minute
   steps; let go at 45: `[ui] sleep timer dialled: 45 min`, the page says *Pause in 45 min.*, the
   header's ring appears.
2. Drag it back to 0 and let go: the timer stops (`Off`).
3. A tap in the middle of the ring (on the number) does nothing; a touch on the ring that does not
   move it leaves a running timer as it was.
4. Dragging past the top does not jump from 120 to 0 (LVGL holds the end).
5. The four dots inside the ring sit where the knob stops at 15, 30, 60 and 90.

### Clock face and wake-up page (2026-12-06)

1. *Clock* view with headlines on (`news <rss url>`), tap: the controls bar is as bright as on the
   lyrics view and the headlines (and the track line) step aside; when the bar hides they are back.
2. Wake-up page, switch off: the top line says *Off: turn it on with the switch*. On, *Weekdays*
   on a Friday evening: *Rings Monday at 6:45*; *Skip the next one*: *Next one skipped. Rings
   Tuesday at 6:45*.
3. *Once* at a time 2 minutes away (a zone with music, nobody minding, the sound low): the line
   says *Rings today at …, then off*; it rings, then `[wake] once: now off` and the switch is off
   when the page opens again, *Once* still the chosen day (`status`: `wake-up off … once`). `wake HH:MM once` does the same from the console.
4. Any view with a wake-up on: a faint bell and its time in the header, left of the sleep ring
   (or of the bars / *Paused*); a tap opens the wake-up page. `wake off` (or a skipped *Once*):
   the bell goes within a second.
5. Wake-up off, open its page and turn the hour roller (or tap a day): the switch turns on, the top
   line says when it rings, the bell appears. Opening the page alone changes nothing.

### Hi-fi power (2026-12-08)

A HEOS player (Denon or Marantz network player) with an amplifier wired to its IR control (or
trigger) connector, its zone in the music server; nobody minding the system going off and on.
Checked on the VIEWE with a DNP-2000NE and a PMA-1700NE on its IR cable (2026-12-08): steps 1-3.

1. `hifi scan`, then `hifi`: every HEOS player on the network is listed; `zones` shows *hi-fi:*
   on the zones matched by name or linked.
2. The panel's own page: a *Hi-fi power* select per zone; pick the player for a zone named
   otherwise and save: `zones` shows the link.
3. `hifi off <zone>`: `[hifi] … amplifier off`, then `… off`; the amplifier goes to standby with
   the player. `hifi on <zone>`: the player, then 4 s later the amplifier.
4. The zone list: a power button on that zone's row, green while on, grey in standby (within ~4 s
   of a change made elsewhere, e.g. in the HEOS app); a tap switches the system, and pauses the
   zone first when it is the followed one and plays.
5. Sleep timer page on that zone: *Then turn the hi-fi off* shows (and not on a zone without a
   hi-fi); on, a 5-minute timer: the music pauses, the volumes come back, then
   `[sleep] … go off in 7 s` and the system goes off. Press play in those seconds: `stays on`.
6. Wake-up in 2 minutes on that zone with the system in standby: `[wake] … switched on: the music
   in 10 s`; the amplifier is on before the first note, then the usual rise.

### Menus, zones and the sleep (2026-12-13)

Any board, direct mode, two zones of which one can be grouped with the other; the sound low.
Console open with `dtr=True, rts=False` (Waveshare or CrowPanel: the VIEWE is on the rack).

1. Open the volume popup on a group (several rows) and drag a slider fast left and right: the
   view behind does not change (it used to swipe and cut the drag). Same on the sleep-timer page.
2. Leave the panel on the settings screen, untouched: dimmed after 1 min, `[ui] menu left open:
   closed` after 2 min, the clock or the lyrics again, then off after `sleep <min>`. Same with the
   library open while music plays: it closes after 2 min, the screen stays on (music).
3. Pick, in the zone list, a zone with nothing loaded: the volume bar acts on *its* outputs (the
   popup lists them), and Play is enabled when the server allows it and starts it.
4. *Play here too* (a zone's *•••*), then *Ungroup* it: `[net] following zone` lands on the zone
   holding the first output (and `pinned zone regrouped` if it was pinned), never on another
   room. Then the library: Play Now an album; `[lib] Play Now "…" on zone <id>: 200` and the music
   starts in that zone. If it does not, keep the `[lib]` line: it says what the server answered.
5. Pause the followed zone (auto mode) while another zone plays: the panel stays on it for 5 min,
   then follows the one that plays.
6. With the library open, ask for the code from the settings page in a browser: the code shows
   above the library.

### Play here (2026-12-13)

Any board, direct mode first, then a companion panel if one is at hand; two zones, music playing
on the followed one, the sound low. Console open with `dtr=True, rts=False`.

1. Open the zone list: each row reads the speakers (a group: each of its speakers, not "+ 1"),
   then a state symbol and the track; every other zone has a *•••*, whose box offers *Move it
   here* or asks it at once. With the followed zone stopped, no box offers it. *Cancel* and a tap
   outside the box send nothing (no `[ui]` line); neither does *Move it here* in a choice, which
   only asks.
2. *Move it* in the second zone's question: `[ui] play here: zone <id>`, then `[net] music moved from zone
   … to …` and `[net] following zone "<second>"`. The music goes on in the second room at the same
   point, the first room is left paused, and the panel shows the second zone's name.
3. Same with the panel pinned to the first zone: the pin moves (in the zone list, the tick is now on
   the second zone).
4. Console `transfer <first zone's name>`: the music comes back the same way.
5. A refusal (e.g. *Play here* towards a zone switched off at the amplifier): a red "Play here
   failed" line, and the panel stays on the zone it followed.

Run on the Waveshare, direct mode, 2026-12-13: steps 2 to 4 from the console (`transfer`), pinned,
"Denon 150 R" to "System Output" and back. Roon answered Success both times; the panel followed
within the same second (`the pin follows the music`), the music went on at the same position
(29.3 s, then 36.6 s on the other zone a few seconds later), the zone it left stayed *paused*
(not stopped). Each move shows "Nothing playing" / stopped for under a second before the track
comes back. Still to do: step 1 and a tap on the button itself (on the glass), step 5, and a
companion panel.
Again on the Waveshare, `auto`, v0.1.41, 2026-12-16: `transfer DNP-2000NE` then `transfer Denon 150
R`, the pin following both ways (`the pin follows the music: now ...`), the track and its position
kept.

### French interface (2026-12-16)

Waveshare and VIEWE. The CrowPanel's firmware is English only (`-DI18N_NO_FR`, flash). The
simulator shows every screen in French at both sizes (`sim/shoot.sh` with `fr` as its third argument); what is left is the
restart, NVS, the pages on a phone and the texts only real Wi-Fi, a real server and a real update
produce. Nothing here plays sound.

1. Flash this build over a panel in use. It comes back in English, as before.
2. Settings → *Language* → *Français*. A box titled `Passer en français ?` with *Redémarrer* and
   *Annuler*. *Annuler*: the list shows *English* again and nothing restarts.
3. Again, *Redémarrer*. The panel comes back in French: settings rows, the clock's date
   (`Mardi 16 décembre`, and `1er` on the first of a month), the weather words.
4. `restart` on the console: still French (NVS). The console stays English, except the screen's
   status line that `status` quotes (`En pause`).
5. From a phone, the panel's page: in French. Save a field; the answer is in French. `/update`
   from a browser: the upload messages and the progress are in French.
6. `lang en`: `[cmd] language en, restarting`, and the panel back in English; then `lang fr`.
7. With an update available: badge, confirm box and progress screen in French.
8. `portal`: join the panel's network from a phone; the setup page is in French. Save the same
   network to reconnect.
9. CrowPanel: Settings has no *Language* row, and `lang fr` answers
   `[cmd] this board's firmware is English only`.

Report anything cut off, overlapping or left in English with a `screenshot` (`backdrop off`
first). Error details from a server (lyrics, update, images) may stay English: note which.

### Hi-fi icon behind a source chosen by hand (2026-12-17)

A HEOS player linked to (or named like) a server zone. Step 3 plays sound: low volume, nobody
listening.

1. `source direct`, then `zone <id>` of that zone, nothing playing anywhere: no icon right of the
   zone's name. The boot log shows `[heos] connected to …` (the players watched quietly).
2. Play the server on that zone: still no icon.
3. Stop the server; start Spotify (or AirPlay) on that player. Within a few seconds the log says
   `[net] zone <id> is silent and its hi-fi plays something else: <player> (icon on)` and a green
   note sits right of the zone's name. Stop Spotify, or pick another zone: `[net] hi-fi icon off`,
   and the note goes.
4. With the note shown, tap it: a box `<player> plays something else. Follow it?` with *Restart*
   and *Cancel*. *Cancel* closes it; *Restart* comes back in *Automatic*, following the player.
5. `source auto`: no note ever (Automatic follows the player itself).
6. The panel's web page while the note shows: the same note at the top, with *Follow it: switch
   to Automatic*. A wrong code: refused, and the page keeps every other field as stored. The
   right code (on the screen, or `[web] code` on the console): the panel restarts in Automatic.

### Lyrics from TextFromTrack without an account (2026-12-22)

Any board, the platform with `POST /api/v1/devices` live, no companion on the network.

1. The panel's page: tick *Lyrics from TextFromTrack*, save (the code on the screen). Within a
   minute the log says `[lyrics] TextFromTrack gave this panel its lyrics token (no account)`, and
   `status` shows `fallback=https://lyrics.textfromtrack.com`. The token is never printed.
2. Play a song with known lyrics: `lyrics status=2`, `source=lyrics server`.
3. `restart`: no second token is asked (the log has no `[lyrics] TextFromTrack gave…` line).
4. Untick, save: `status` shows no fallback and no lyrics token; nothing is asked any more.
5. The setup portal (`portal`): the same box, ticked or not as the page left it; saving with it
   ticked does step 1 after the restart.
6. Platform side, admin: `GET /api/admin/device-tokens` lists the panel's token as used today.

### Link a panel to a TextFromTrack account by QR code (2026-12-22)

Any board, the platform with `POST /api/v1/devices/link` live, a verified TextFromTrack account.

1. Settings → *TextFromTrack account* → *Link…*: the box shows *Asking TextFromTrack…*, then a QR
   code and a code `XXXX-XXXX`; the log says `[lyrics] link this panel: open … and accept`.
2. Scan with a phone: the page asks to sign in, then *Link this TFT Panel?* with the same code.
   Accept. Within 5 s the box says *Linked*, the log `[lyrics] linked to the listener's TextFromTrack
   account`, and `status` shows `fallback=https://lyrics.textfromtrack.com`. No token is printed.
3. Play a song with known lyrics: `lyrics status=2`; the account's page lists a token *TFT Panel*.
4. Start again and close the box without scanning: nothing changes; start again and wait
   10 minutes: *The code has expired*.
5. `lyrics link` on the console does step 1 without the screen (open the printed address).

### News feed behind a redirect (2026-12-22)

Any board with Wi-Fi. Checked on the CrowPanel, 2026-12-22.

1. `news http://www.lemonde.fr/rss/une.xml` (http → https): `[http] 301, following to
   https://www.lemonde.fr/rss/une.xml`, then `[news] N characters of headlines`. Before the fix:
   `[news] no feed: HTTP 301`.
2. `news https://www.francetvinfo.fr/titres.rss` (another host) and
   `news https://www.ladepeche.fr/communes/toulouse,31555.rss` (same host): headlines both times.
3. With lyrics from TFT-LYRICS-API and a token: `status` shows `lyrics status=2` on a song with
   known lyrics (the token still goes to its own server).
4. Put the feed you use back (`news <url>`).

### Setup portal away from the stored network (2026-12-22)

Any board, with its stored Wi-Fi out of reach (taken elsewhere, or `wifi NoSuchNet x` and the real
network typed back in step 4). Checked on the CrowPanel with an iPhone, 2026-12-22.

1. After a minute: `[portal] AP … up`, then `[net] setup portal open: not trying "<ssid>" until a
   scan hears it`, then `[net] Wi-Fi scan: N networks`. No `NO_AP_FOUND` lines after it, and no
   `Wi-Fi scan could not start`.
2. Join the panel's network from a phone: the setup page comes up within a few seconds (the log
   stamps `a device joined` and the first `GET`), and it lists the networks around.
3. Leave the page open a minute: the phone stays on the panel's network. On an iPhone the sheet's
   button turns from *Cancel* to *Done* once the page has been shown.
4. Pick the network, type its password, save: the panel restarts and joins it.
5. Back home with the stored network in reach and the portal open, no phone on it: within a
   minute `[net] "<ssid>" heard again, joining`, and the portal closes on its own.

### Flash headroom

**LVGL cut to what the panel draws** — any board; the simulator already proved every screen
byte-identical, so this is about what only the glass shows.

1. The cover view with a real cover: the dithered backdrop and the thumbnail look as before.
2. `portal` (or a first run): the QR codes scan.
3. A keyboard (Wi-Fi password, library search): keys and pressed state draw.
4. Settings, colour test (*Show*): the grey ramp runs smoothly from black to white.

**Framework trims, CrowPanel only** — flash it over USB the first time, never OTA.

1. Wi-Fi joins the home network and holds; `status` shows it connected after a few minutes.
2. `portal`: the access point appears and its page opens from a phone (saving the same network
   is enough; it reconnects).
3. The settings page opens from a browser on the LAN.
4. HTTPS: lyrics from an `https://` server, the weather, the news; `ota check` finds the latest
   release on GitHub. This is the way out: it must pass before anything else counts.
5. Upload the same image through the settings page: the panel restarts on it and, 90 s later,
   logs `[ota] … confirmed working, rollback cancelled` (the way back without a cable).
6. Companion mode and direct mode: play, pause, volume with the sound low. After 24 h of normal
   use, `status`: heap stable, no restart.

## Results block

Copy once per board, fill in, paste into the pull request.

```
Board: <CrowPanel | Waveshare | VIEWE>   firmware: <version from the boot line>
[ ] 1 backup        [ ] 2 flash         [ ] 3 colour bars   [ ] 4 touch corners
[ ] 5 Internet      [ ] 6 companion     [ ] 7 direct        [ ] 8 timing, lead = ___ ms
[ ] 9 render        [ ] 10 update       [ ] 11 rollback
[ui] scroll lines:
<paste the three lines>
Change sections run: <names>
Notes:
```
