# TFT Panel — user guide

TFT Panel turns a 7" touch screen (Elecrow CrowPanel 7", Waveshare ESP32-P4 7B or VIEWE ESP32-P4 7")
into a remote for the music you play on your music server, and a screen that shows it: pause, skip, change the
volume, pick the zone, search your library and start an album, all with a touch — while the cover
and the words of the song scroll in time with the music.

![TFT Panel](media/hero.png)

*All pictures in this guide come from the panel itself, in its showcase mode: the song, lyrics,
zones and cover are invented.*

## What you need

- One of these screens, and a USB-C cable that carries data:
  - **Elecrow CrowPanel ESP32 Display 7.0"** (DIS08070H), board **V3.0**;
  - **Waveshare ESP32-P4-WIFI6-Touch-LCD-7B** (1024×600);
  - **VIEWE ESP32-P4 7"** (UEP4S070H1024V600C-WB-C, 1024×600).

  Other screens are not supported, even look-alikes with the same ESP32-P4 chip and the same display
  controller (for example the Guition JC1060P470C): their display needs different settings, and the
  installer would give them the Waveshare firmware. Their screen would stay dark.
- A **Roon** system. The panel can get what is playing in either of two ways:
  - **straight from your music server**, with nothing else running. You enable *TFT Panel* once in
    Roon's Settings → Extensions and it is done; lyrics then come from a companion if you run one,
    else from the fallback LRCLIB-compatible server you give it (the public lrclib.net, or your own
    mirror);
  - from the free **TextFromTrack companion** on a computer of the same network, which also finds,
    ranks and lets you correct the lyrics. Several passages below assume it, because it is where
    the lyrics are managed rather than merely looked up.
- Your **Wi-Fi** network name and password (2.4 GHz).

## 1. Install the firmware (once)

### Before you flash: save what is on the board

Whatever your screen came with — a vendor demo, another firmware — is **overwritten and cannot be
downloaded again from anywhere**. Saving it first takes one command and a few minutes:

```bash
tools/backup-firmware.py --port /dev/cu.usbserial-XXXX     # Windows: COM5
```

It says what the board is and which image it takes, copies the whole flash to
`~/tft-panel-backups/`, writes the copy's `sha256` beside it, **and then reads the flash back to
check the copy against the board**. If anything is short or different it tells you there is no
backup rather than leaving you a file that looks like one. Nothing is written to the board.

One day, to put it back: `tools/backup-firmware.py --port … --restore <the .bin>`. That restores
the settings too — a restored panel rejoins your Wi-Fi and finds its music server with nothing to
set up again, because the copy holds the panel's whole memory. Which is also why the file deserves
the same care as a password, and should never be attached to a bug report.

It is also the only thing that tells the two ESP32-P4 boards apart before you flash them — the
browser installer sees one chip for both, and the wrong image leaves the screen dark. If you
already flashed and the screen stayed black, plug in the USB cable and read the serial console
(`pio device monitor`): the firmware says **WRONG BOARD** and names the image you need.

### Flash it

1. On a computer, open the [web installer](https://r45635.github.io/tft-panel/install.html) in **Chrome or Edge**.
2. **Say which screen you have.** The page asks, because it only sees the chip and two of the three
   boards answer to the same one — picking for you would risk leaving a panel dark.
3. Connect the panel with the USB-C cable — on the Waveshare, the port marked **USB 1.1** — click
   **Connect** and pick the serial port. The dialog then offers **Install**, and names the screen you
   chose, so you can check it one last time. It takes about 3 minutes on the CrowPanel, about a
   minute on the ESP32-P4 boards.
   - CrowPanel and VIEWE: the port is called *USB Serial*, *CH340* or *usbserial*.
   - Waveshare: *USB JTAG/serial debug unit* or *usbmodem*.
4. CrowPanel or VIEWE on Windows: if no port shows up, install the
   [CH340 driver](https://www.wch-ic.com/downloads/CH341SER_EXE.html) and plug the panel again.

After this, updates come over Wi-Fi (see [Updates](#updates)).

## 2. The first start, screen by screen

Half a minute, from the screen you meet when you plug it in to the clock it settles on. Nothing
here is typed except your Wi-Fi password.

![The first start, from the setup screen to the clock](media/first-start.gif)

*Better quality: [first-start.mp4](media/first-start.mp4). The song, the networks and the password
in the picture are invented.*

| | What you see | What to do |
|---|---|---|
| 1 | **Set up TFT Panel**, two QR codes | Tap **Set up on this screen**, or scan the codes with a phone |
| 2 | **Choose your Wi-Fi** | Tap your network |
| 3 | A keyboard | Type the password, **Connect** |
| 4 | **Looking for your music server…** | Nothing. It is searching; this is the normal wait |
| 5 | The song, its words in time with it | Swipe for the cover, swipe again for the clock |

If step 4 never ends, the panel is on your network but nothing answered: see
[Troubleshooting](#troubleshooting). If the screen stays dark from the start, it is not the Wi-Fi —
it is the wrong firmware for your board, and the USB serial console says **WRONG BOARD** with the
image you need.

## 3. Connect it to your Wi-Fi, in detail

On its first start the panel shows two QR codes and a button. Two ways to go on:

![Wi-Fi setup](images/wifi-setup.png)

**On the panel itself** — tap **Set up on this screen**. The panel lists the Wi-Fi networks it
hears, strongest first; tap yours, type its password on the keyboard (**Show** reveals it) and tap
**Connect**. An open network needs no password.

![Networks the panel hears](images/wifi-list.png)

![Password keyboard](images/wifi-keyboard.png)

**With a phone** — useful for a hidden network, or to enter the companion's address:

1. Scan the **first** code with your phone: it joins the panel's own network.
2. Scan the **second** one: the setup page opens and lists the networks the panel hears. Tap
   yours, type its password, **Save**. A network that is not listed can be typed by hand.

The panel restarts, joins your network and looks for a music server — this is what it shows while
it does, and it is nothing to worry about for the first few seconds:

![Looking for your music server](images/searching.png)

It finds the music server, or the companion, by itself. With both on the network, music starts
through the companion at once, and a grey line says once how to let the server take over (enable
the panel in its Settings > Extensions); once you do, music comes from the server and lyrics from
the companion, without a break; **Settings > Music from** says what it found. Only 2.4 GHz networks
work (most routers offer both). To move the panel to another network later: **Settings > Wi-Fi >
Change...**. If the companion is
on another network segment, its address (and its access token, if you set one) can be typed on
the same setup page.

## 4. Lyrics and cover

Roon serves no lyrics of its own, so the panel is told where to find them, on
[its own page](#8-the-panels-own-page). It climbs a ladder: a **TextFromTrack companion** found on
your network always comes first — one container anywhere, `ROON_ENABLED=false`, nothing to enable in
Roon, and the panel finds it by itself (from v0.8.0, with a TextFromTrack account token, the companion
also asks TFT-LYRICS-API, the TextFromTrack lyrics service, and the panel needs nothing for it; anyone can create a free TextFromTrack account,
verify the address, then make a token with the *lyrics* scope); when there is none, it asks the **fallback lyrics server**
typed on the page, any LRCLIB-compatible address (the public lrclib.net, or your own mirror, or TFT-LYRICS-API with no
companion at all: `https://lyrics.textfromtrack.com` as the fallback server and, in the **lyrics token**
field, a TextFromTrack token made with the *lyrics* scope — free, 250 lookups a day per account, and
the panel spends one per song — or, with no account at all, tick **Lyrics from TextFromTrack** on the
setup page or the panel's page: the panel gets its own token, 250 songs a day, and sends the songs it
looks up to TextFromTrack; your own account's token typed in the field replaces it, untick to stop; or, in
**Settings → TextFromTrack account → Link…**, scan the QR code with your phone, sign in and accept: the panel
gets a token of your account by itself, nothing to copy); with
neither, the screen says what is missing and where it is typed, and the panel looks again every
minute. Set the fallback to *none* if you came for the controls and the cover. The companion is also
what gives you *your* lyrics: the `.lrc` files beside your music, the words in your tags, the wrong
ones replaced, a per-song offset that is remembered — a companion from v0.7.1 answers the panel from
that same chain. The page says, under the field, which one the panel is asking today.

The panel follows the zone that is playing. The current line is large, the lines around it
dimmed; they slide up as the song goes.

![Lyrics](images/lyrics.png)

**Swipe left or right** to switch to the cover view, and back. The panel remembers your choice.
A song without lyrics shows the cover view by itself, and returns to the lyrics as soon as
there are some.

**Tap the progress bar** to jump there, or drag along it and lift where the song should go on.
Some streams cannot seek: the bar then does nothing.

![Cover view](images/cover-view.png)

![Scrolling lyrics](media/lyrics.gif)

## 5. Controls

**Tap** the screen to show the controls (they hide after a few seconds): zone, previous,
play/pause, next, volume − / +, settings.

![Controls](images/controls.png)

- **Zone**: follow the playing zone (*auto*), or stay on one zone. When the panel also
  follows a HEOS hi-fi (Denon, Marantz), the list has two parts: *Music server*, and *Other
  sources: Spotify, AirPlay, TV...*, where each player says what it plays from (*Spotify*,
  *AirPlay*, *TV / input*...). A player that plays your music server's own stream is not listed
  there: it is the same music as the server's zone. A zone in the other part moves the panel
  there: pick your music server's zone while Spotify still plays on the hi-fi, and the panel stays
  on the server until the hi-fi starts a new stream; pick a player under *Other sources* while
  the server plays, and it stays there until the server starts playing again. One exception: a
  server zone that is silent while its own hi-fi plays something else (Spotify on the same
  network player) shows that player, since it is the same box; the panel comes back to that zone
  when the server plays again. Its hi-fi is the one linked to it, or the player named like it.
  With *Music from* set by hand to the server or the companion, the panel does not follow the
  hi-fi: when the zone shown is silent while its hi-fi plays something else, a small note in a
  green circle appears right of the zone's name. Tap it to switch to *Automatic* (the panel
  restarts). The panel's web page shows the same note at the top, with a button that does the
  same (it asks the code on the panel's screen, like any change there).

  ![Zones](images/zones.png)

- **Queue**: the note button shows what plays next in the zone; tap a track to play from it.

  ![Queue](images/queue.png)

- **Hi-fi power**: a zone that plays on a HEOS network player (Denon, Marantz) gets a **power
  button** in the zone list: green when the system is on, grey in standby. One tap switches the
  player off **and the amplifier wired to it** (by its IR control cable, trigger or network, as
  the player was set up), the way the HEOS app does; another tap switches both on. Switching off
  the zone you follow while it plays pauses it first. The panel finds the players on your network
  by itself and matches one to a zone named like it (*DNP-2000NE* and *Denon DNP-2000NE*); when
  the names differ, pick the player for that zone on [the panel's own page](#8-the-panels-own-page).
  The music server's own app has no such switch for these players: this is the panel speaking to
  the player directly.

- **The zone list**: each row shows, on its first line, the zone's speakers (a group lists each
  of them: *Kitchen + Dining Room*), and below, its state as a symbol (▶ playing, ❚❚ paused,
  ■ stopped) and what it plays, which scrolls when it is long. Tap a row to follow that zone.
  A zone that can take the music has a **•••** button. Nothing happens before you answer the
  question it asks (when there is a choice, you first pick the action):
  - **Move it here** takes what you are listening to there, at the same point in the song, and
    pauses it where it was. The panel follows the music to its new room.
  - **Play here too** groups the two zones: both play the same thing (only where the music server
    says they can play together).
  - **Ungroup**, on a group, splits it again.
  - **Cancel** (or a tap outside the box) does nothing.
  The question says what will happen ("Ungroup these speakers? Kitchen + Dining Room go back to a
  zone each."), and its green button is the only one that does it.

- **Volume**: tap the number between − and + for a slider and **Mute**. In a group, every speaker
  gets its own slider and its own mute (a big amplifier and a small speaker rarely want the same
  level); the bar's − and + still step all of them together, each in its own scale, and the bar's
  number is the speaker you grouped from.

  ![Volume](images/volume.png)

  ![Volume of a group](images/volume-group.png)

- **Sleep timer**: pauses the music in 5 minutes to 2 hours. Its page opens from the small ring at
  the top right (it shows, faint, while the controls are up), from a **hold on play/pause**, or
  from Settings. **Turn the big ring with a finger** like a kitchen timer (once round is 2 hours,
  in 5-minute steps; the number follows your finger and the timer starts when you let go, back to
  0 stops it; faint dots mark 15, 30, 60 and 90 minutes), or tap a duration; *+15 min* for more time, *Stop* to cancel. While it runs the
  ring shows the minutes left on that 2-hour face. With *Let the song finish first* on, the song playing when the time is up plays to its
  end. The volume eases down over the last 30 seconds, on every speaker of the zone, and comes back
  to where it was once the music is paused, so the morning does not start loud; the screen goes
  dark with the music (a touch wakes it). While it runs, the ring in the header shows the minutes
  left and empties as they pass. **No light** is for falling asleep to the music: while the timer
  runs the screen goes black 10 seconds after the last touch, and once black only a touch lights it
  again: not the timer's end, not the music starting again, so it never wakes you. After a touch it
  goes black again 10 seconds later while the timer still runs. It is on unless you turn it off,
  and stays as you leave it. **Then turn the hi-fi off** (shown when the zone has a hi-fi, see
  *Hi-fi power* above) switches the player and its amplifier off a few seconds after the pause,
  once the volumes are back, so the whole system goes to sleep with you; if someone presses play
  again in those seconds, it stays on.
  Every speaker is put back to its own level after the pause and checked a few seconds later (sent again if one did not take; if the panel restarted in
  the middle, it puts them back as soon as the music is stopped), so the next play starts at the
  usual volume. The page remembers the last duration you picked (it is outlined), and a **hold on
  the ring** in the header starts it again without opening anything.

- **Wake-up**: from Settings, or *Wake-up* at the top of the sleep timer's page. Pick the hour,
  the minutes, the days (*Once*: the next time that hour comes, then it turns itself off; *Every
  day*, *Weekdays* Monday to Friday, *Weekends*) and **the zone** it plays in (the one
  followed when you turn it on, until you choose another; a zone renamed by grouping is found again
  by its name). Picking a time or days turns it on (the switch at the top turns it off again); the
  line at the top says when it rings next (*Rings tomorrow at
  6:45*) or that it is off. While one is set, a small **bell and its time** sit in the header
  (left of the sleep timer's ring); a tap on them opens the page. *Skip the next one* lets a day off go by without turning it off.
  **Music** names what to wake up to (a playlist, an album, an artist or a track, typed once): at
  that time the panel searches the library for it and plays it, or plays what the zone had when
  nothing is found or nothing is named. The panel follows that zone, the music starting from silence and
  rising to the **wake level** over a minute; if the zone already plays, it is left alone. The wake
  level is remembered per speaker: the first wake-up takes the volume it finds, and **touching the
  volume** during the rise or in the 2 minutes after it makes that the level of the mornings to
  come, whatever the volume was left at the night before. The page shows it (*Up to 24: forget*); a tap
  forgets it, and the next wake-up takes the volume it finds again (console `wake level`, `wake
  level reset`). A zone
  with a hi-fi in standby is **switched on first** (player, then amplifier), and the music starts
  about 10 seconds later, once the amplifier is up. During
  the 10 minutes before, the screen comes out of the night like a **sunrise**: warm, from black to
  its usual brightness, on the clock. A *Good morning* banner
  offers **Stop** (pause, and the usual volume back for the next play) and *Let it play*. Pausing
  it during the rise also ends it, the usual volume back. Afterwards the panel follows the zone it followed
  before. The idle clock shows *wake-up 7:30* when it rings within a day. It needs the clock set.

  **Wake-up radio** (with a HEOS hi-fi, Denon or Marantz): an internet radio address, typed on
  [the panel's own page](#8-the-panels-own-page) (*Wake-up radio*). The wake-up's zone list
  offers the HEOS players too: a wake-up on a player plays that radio (a player has no library
  to search, and after Spotify its own queue is empty). It is also the **backup** of a wake-up on
  your music server: if the server does not answer, or the zone stays silent after the play, the
  panel plays the radio on that zone's HEOS player instead and the volume rises there the same
  way. The zone's player is the one linked to it for the hi-fi power (or named like it). It needs
  *Music from* set to *Automatic*. The music line of the page then ends with *radio backup*.

  ![Wake-up](images/wake-up.png)

- **Night screen**: in Settings, *Night screen* makes the screen dimmer (25 % at most) and warmer
  from 21:00, 22:00, 23:00 or midnight until 7:00, timer or not. It needs the clock to be set.

  ![Sleep timer](images/sleep-timer.png)

- **Lyrics timing**: if the lyrics run early or late for a song, **press and hold** the lyrics,
  then *Earlier* / *Later* (by 0.25 s) or *Reset*. It is saved for that song.

  ![Lyrics timing](images/lyrics-timing.png)

## Find music

The controls bar has a **folder** button: the music library (on all three screens; on the
CrowPanel since v0.1.17).

![Library](images/library.png)

- **Search**: the green cursor blinks in the field; type an artist, album or track on the
  keyboard, then **Search**. The results come
  by kind (artists, albums, tracks…); tap one to open it.
- **Browse**: Roon's own menus — Library (artists, albums, tracks, composers, tags), playlists,
  radio, genres.
- **◀** goes back one level; **Show more** loads the rest of a long list.
- A row with a green **▶** can be played: tap it and choose **Play Now**, **Add Next**,
  **Queue** or **Start Radio**. It plays on the zone shown at the top right (*Plays on: …*),
  the one the panel follows; pick another zone with the zone button first.

![Play options](images/library-actions.png)

Browsing from the panel does not move what Roon's other apps or the companion's web player are
showing.

### From what is playing

On the **cover view**, the artist and the album under the title are tappable: the artist opens
that artist's albums, the album opens its track list, ready to play. When the name is not exactly
one thing in your library — several artists on a track, an album title shared by other records —
the panel shows what it found and lets you choose rather than opening a guess.

## 6. Settings

The gear button opens the settings: brightness, colour warmth, when the screen turns off, how
far ahead the lyrics show, the blurred cover background, smooth scrolling, the idle clock and its
time zone, the zone, forgetting the Wi-Fi, the firmware version and updates.

With a HEOS hi-fi, **Follow the TV on the hi-fi** (off by default) decides whether a player on its
TV, optical or AUX input counts as music: off, the automatic choice stays on your music server
while the TV is on (the player is still in the zone list, to pick by hand); on, it moves to the
player like for Spotify. Bluetooth always counts.

**Language** (Waveshare and VIEWE panels): *English* or *Français*. The panel asks, then restarts
in that language; its setup screen and its own page follow. The CrowPanel stays in English: its
flash has no room for a second language. On the serial console: `lang fr` or `lang en`.

![Settings](images/settings.png)

**Colour warmth**: this panel's white is bluish. *Colour test* shows white, greys and colours
with a live slider: move it until the white looks neutral to you.

![Colour test](images/colour-test.png)

## 7. The clock, the weather and the news

The clock is both an idle screen and a view of its own: swipe to it like the lyrics and the cover.
After a minute without music the panel shows it by itself, dims, and turns the screen off after the
delay chosen in the settings. A touch, or music starting, wakes it.

![Idle clock](images/idle-clock.png)

Give it a **town** and it shows the temperature, the sky and today's range beside the time. Towns
share their names, so add what tells yours apart: `Montreal, Canada`, `Paris, Texas`,
`Lyon, France`. The page says which town it settled on, with its coordinates, and says so plainly
when it cannot find the one you meant.

The title under the date is the track the panel is following, which may well have finished hours
ago. So that you can tell one from the other at a glance, **five small bars dance in the top right
corner while music is playing** and disappear when it stops — the lyrics and cover views have their
progress bar for that, the clock had nothing.

Give it the address of an **RSS or Atom feed** and the headlines slide under the clock at reading
pace. Both are typed on the panel's page, below. If nothing slides, the page says why, under the
field: the feed did not answer, or the address holds a web page rather than a feed. An address
that has moved (a newspaper's old `http://` address, or its old domain) is followed to where it
went, so the one you copied from the site works as it is.

## 8. The panel's own page

Everything that has to be typed lives on one page, in any browser on your network:
`http://tft-panel-xxxx.local` — the settings screen shows it as a QR code, and its name, board,
address and firmware are written at the top, so two panels are never confused. The QR closes
itself as soon as the page asks for the code, which is shown on the same screen it was covering.

It carries where the music comes from, the companion's address and token, the fallback lyrics
server and its token, the weather town and the news feed, and - once the panel has heard HEOS
players on the network - **which player switches each zone's hi-fi** (*Automatic* = the one named
like the zone, if exactly one is; *None* = no power button for that zone).

Changing something asks once for the **six digits shown on that panel's screen**: being on the
network is not enough, you have to be in front of it. After that the panel remembers your browser
for a month, so later changes are two taps; *Forget this browser* on the page undoes that, and so
does forgetting the Wi-Fi or erasing the panel. A firmware upload always asks for a fresh code.

## Updates


The panel looks for a new version every day. When there is one, **Update** appears at the top:

![Update available](images/update-available.png)

Tap it and confirm. The panel downloads the update, **checks its sha256 against the one published
with the release** and refuses it if a single byte differs, then restarts (about a minute).
Don't unplug it meanwhile — the screen says so, and shows how far it has got. There is nothing to
back up first: the version you are running stays in the other half of the flash, and the panel
returns to it by itself if the new one never starts properly.

![Update confirmation](images/update-confirm.png) ![Updating](images/update-progress.png)

### From a computer instead

Open `http://tft-panel-xxxx.local/update` (the name is shown in the settings, under *About*),
choose a firmware file, and type the 6-digit code the panel shows:

![Upload code](images/upload-code.png)

Beside the file there is a box for the **sha256** published with each release, in the
`…-vX.Y.Z.sha256` file next to the firmware. Paste it and the panel refuses the upload unless
every byte matches, naming both digests so you can see which file you actually have. Leave it
empty and the panel still tells you the digest of what it received, so you can compare afterwards.

The panel shows the same *Updating… do not unplug* picture as it does for an update of its own,
from the first byte to the last, so you can see it working from across the room. If it refuses the
file, it says so on its screen too, and goes back to what it was doing.

A wrong code is used up the moment it is refused: read the new one on the screen, or reload the
page. And whatever happens here, the version you are replacing stays in the other half of the
flash until the new one has proved it starts.

## Troubleshooting

| You see | Do this |
|---|---|
| The setup QR codes come back | The panel cannot join your Wi-Fi for a minute: check the password, or that the network is 2.4 GHz. |
| "Looking for the TextFromTrack companion" | Start the companion on its computer; same network as the panel. If it runs on a laptop with a dock or a second network adapter, give the panel its address on the panel's page instead: a machine can announce an address that is not reachable from the panel. |
| "Looking for your music server, or a TextFromTrack companion" | A new panel uses whichever answers: the music server itself, or the companion. Check that one of them runs on the same network as the panel. |
| "One step left: in its Settings > Extensions, enable TFT Panel" | The panel found the music server: open Roon → Settings → Extensions and enable it once. |
| The panel says *Paused* while music is playing | The panel shows what your music server is playing, and nothing else. Sound sent to the same amplifier from somewhere else — AirPlay, Spotify Connect, Bluetooth, an input on the amplifier — is invisible to it: the zone really is paused. With a HEOS player (Denon, Marantz) on the network, the automatic choice follows the player while it plays and the music server does not (a TV or other input only with *Follow the TV on the hi-fi* on), and comes back to the server when it plays again; the zone list moves it either way by hand; *Music from* → *The hi-fi itself* follows the player always. Either way the panel shows whatever comes out of the hi-fi, from any service, with lyrics from the Lyrics setting. |
| The weather shows the wrong town | On the panel's page, add a region or country after the name (`Paris, Texas`). |
| The page says the code is wrong | The code on the screen changes every five minutes; read the new one. |
| "No lyrics found for this track" | The lyrics server found none; the cover view shows instead. |
| *Lyrics unavailable: token refused* (up to v0.1.23: *HTTP 401*) | The lyrics server asks for a token and refused this one (or none is set): type it again in the lyrics token field of the panel's page. |
| *Lyrics unavailable: token not allowed lyrics* (up to v0.1.23: *HTTP 403*) | The token is valid but its account may not use this lyrics server: for TFT-LYRICS-API, verify the account's e-mail address, or make a token with the *lyrics* scope. |
| *Lyrics unavailable: daily lyrics limit reached* (up to v0.1.23: *HTTP 429*) | The lyrics server's daily quota for this token is spent; lyrics come back the next day. The panel does not ask again for this song. |
| *No lyrics source* on every song | No companion is on your network and no fallback server is typed, and the screen says so with the address of this panel's page. That page takes either answer: run the TextFromTrack companion on your network (the panel picks it up within a minute, no restart), or type the address of an LRCLIB-compatible server. It also states, under the field, what the panel is asking today and whether a companion was found. |
| Lyrics early or late for one song | Press and hold the lyrics, adjust *Earlier* / *Later*. |
| Lyrics early or late for every song | Settings → *Lyrics ahead by*. |
| The screen looks bluish or yellowish | Settings → *Colour test*, move the warmth slider. |
