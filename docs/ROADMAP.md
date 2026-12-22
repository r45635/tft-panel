# Roadmap

## Phase 0 — hardware bring-up (done)

- [x] Toolchain: PlatformIO + pioarduino 55.03.312-1, LVGL 9.6.0, builds and flashes (460800 baud)
- [x] PSRAM 8 MB / flash 4 MB detected, RGB panel + bounce buffers created, LVGL running
- [x] PCA9557 found at 0x18, touch reset sequence applied
- [x] GT911 touch: answered once the touch flex was seated (id 911, fw 0x1060, 0x5D)
- [x] Visual check: colour bars in R/G/B order, gradient smooth, no drift or flicker
- [x] Touch mapping (dot follows the finger, axes not mirrored), backlight slider (PWM 5 kHz)

## Phase 1 — connected client (done)

- [x] Settings in NVS only (`src/net/settings.*`): Wi-Fi, companion address, access token, pinned zone
- [x] Wi-Fi setup without touch: WPA2 soft AP `TFT-Panel-XXXX` (password random once per device, kept
      in NVS) + captive page; the setup screen shows two QR codes (join the AP, open the page)
- [x] Companion discovery via mDNS `_textfromtrack._tcp`, manual address fallback, optional `ACCESS_TOKEN`
- [x] HTTP client + JSON (zones, now-playing, lyrics) in a core-0 task, 500 ms polling, position
      extrapolated locally and clamped to Roon's whole-second window
- [x] Lyrics fonts with accents: Noto Sans Latin + Latin Extended-A, rendered at run time (tiny_ttf)
- [x] Serial console for development (`help`)
- [x] End-to-end on the real network: phone setup, mDNS, zone, synced lyrics, track change
- [x] Internal RAM kept for Wi-Fi: LVGL and JSON allocate in PSRAM (steady ~120 KB free)
- [x] Lyrics layout bounded (neighbours 1 line, current ≤ 2, "…"), all of General Punctuation in the
      font (U+2010 in "Jean‐Luc" showed as a box), FPS overlay off; checked with `demo` + `screenshot`
- [x] Timing: PositionClock (window ~36 ms on the board) + 250 ms display lead
- [x] Eye check on the real LCD (white balance picked on the colour test card)
- [x] Flash budget: the CrowPanel image was 1,889,435 B of its 2,031,616 B OTA slot on 2026-11-14
      (93.0 %); with direct mode it became 95.3 %, and at **v0.1.23 it is 1,990,576 B — 97.98 %,
      41,040 B left** (v0.1.21: 1,983,840 B), which is now the binding constraint of this repo. 🪤 Measure the *published
      image*, `firmware.bin`, against the slot: that is what has to fit. The linker's own line
      (`Flash: 95.7 % (used 1945023 bytes)`) counts the application without the image header and
      padding, so it reads ~38 KB smaller and makes the headroom look like twice what it is. The P4 boards have 6 MB
      slots and sit near 35 % (VIEWE) and 56 % (Waveshare, which also carries the C6 firmware).
- [x] Where those bytes go: `tools/flashmap.py <env>`, read out of the link map PlatformIO already
      writes beside the image and checked against the ELF's own section sizes before it prints
      anything — a wrong table is worse than no table, so it refuses to print one that does not add
      up. `python3 -I tools/test_flashmap.py` covers the four ways of reading an ld map wrongly,
      each of which produced a confident wrong table while the tool was written (the funniest
      charged 168 KB of strings shared by the whole firmware to Arduino's `FS.cpp.o`), and a fifth
      trap found later: `firmware.map` can be another link's map (CMake's compiler check, run when
      the IDE re-configures, writes the same file), so the tool now refuses a map that does not link
      this environment's objects and says to rebuild (2026-11-23).
      At v0.1.20 the CrowPanel's image is: **LVGL 372,417 B (18.9 %)**, this repo's `src/`
      216,070 (11.0 %), read-only strings merged across every object 174,457 (8.9 %), the Wi-Fi
      stack (net80211 + lwip + pp + wpa_supplicant + phy) ~415,000 (21 %), TLS
      (mbedcrypto + mbedtls + x509) ~160,000 (8 %), the two embedded Noto faces 49,444, and
      tft-core-client 30,747.
      Three candidate savings, measured rather than guessed, in the order they are worth taking:
      - **The three stock LVGL Montserrat faces cost 72,712 B and are there for 17 glyphs.**
        `lv_font_montserrat_28` (37,309), `_20` (21,811) and `_14` (13,592) are in the image only
        as the `f->fallback` symbol font (`src/app/fonts.cpp`) and as the fallback if tiny_ttf
        fails to load NotoSans — `grep -rhoE 'LV_SYMBOL_[A-Z_]+' src/ | sort -u` finds 17 symbols
        actually drawn, against the full Latin alphabet each face carries. A symbols-only subset of
        each should save on the order of 60 KB, which more than doubles the headroom;
        `tools/fonts/build_fonts.sh` already builds fonts. The cost is real: the tiny_ttf failure
        path would lose readable Latin text, so keeping `_14` whole as the emergency face and
        subsetting only `_28` and `_20` still saves ~47 KB. Not attempted yet.
      - **mbedTLS error strings, 13,298 B** (`libmbedcrypto.a(error.c.o)`):
        `CONFIG_MBEDTLS_ERROR_STRINGS=n` drops `mbedtls_strerror`'s tables. Read what the OTA and
        lyrics error paths actually print before taking it — a TLS failure that reports a bare
        number is a bad trade on a device with no debugger attached.
      - Rejected for now: the full Mozilla CA bundle, `x509_crt_bundle.S.o`, 17,260 B. Trimming it
        to the roots GitHub uses recovers most of it, but the panel is meant to accept any
        LRCLIB-compatible lyrics server its owner points it at, and breaking TLS to one of those
        is worse than the bytes. 🪤 On the P4 boards the same bundle costs 68,839 B.
      Not a saving: `vfprintf` + `svfprintf`, 26,558 B, are earned — `%.4f` for the weather
      coordinates and `%.1f dB` for volume.
      The P4 images are dominated by something else entirely: the Waveshare embeds the C6 Wi-Fi
      firmware, `esp32c6.bin`, **1,226,976 B — 36 % of its 3,508,320 B image**.

## Phase 2 — lyrics and controls UI (in progress)

- [x] Lyrics stage: current line large, neighbours dimmed, per-track offset + display lead
- [x] Controls bar on tap (auto-hides after 6 s): play/pause, prev/next, volume −/+ (number, dB,
      incremental; hidden when the zone has none), zone picker with "follow the playing zone"
- [x] Cover as a blurred, darkened full-screen backdrop (`backdrop on|off`)
- [x] Smooth scroll between lyric lines (`scroll on|off`) — to check by eye on the LCD
- [x] Cover thumbnail next to the title (one 56 px fetch feeds thumbnail and backdrop)
- [x] Screen dimming / sleep when nothing plays (`sleep <min>|off`, a touch wakes it) — dim, off and
      wake checked on the board
- [x] Cover view: big cover + large title/artist + current lyric line, circular swipe between
      views, saved choice, automatic when a track has no lyrics
- [x] Flickering dots on the LCD: gone (fewer redraws, 20-line bounce buffers, 64-byte cache lines) — confirmed by eye

## Phase 2b — product basics (done 2026-11-07)

- [x] Final partition table (2 × 1984 KB OTA slots + coredump), firmware version from git tags
- [x] OTA from GitHub releases: daily check, header badge, on-screen confirmation, SHA-256, rollback
- [x] Local upload page with an on-screen code; install + rollback verified on the board
- [x] Release script + browser installer (ESP Web Tools on GitHub Pages); releases published since
      v0.1.0, **v0.1.19** on 2026-11-15 carries all three boards, **v0.1.23** (2026-11-21) is the latest
- [x] Settings screen, idle clock (SNTP + time zone), volume slider + mute, per-track lyrics offset

## Second screen: Waveshare ESP32-P4 7B (2026-11-11)

- [x] Board layer split per screen (`src/board/board_*.cpp`, `pins_*.h`), shared restart and colour warmth
- [x] Waveshare ESP32-P4-WIFI6-Touch-LCD-7B: MIPI-DSI 1024×600 (EK79007, turned 180°), GT911, backlight,
      Wi-Fi through the ESP32-C6 (factory C6 firmware works) — end to end with the companion
- [x] Interface scaled from the 800×480 grid (`src/layout.h`), fonts and covers included
- [x] Releases carry both boards; web installer picks by chip (ESP Web Tools 10.4.0)
- [x] Over-the-air update on the P4 from a real release (fake-older build, `ota install`) and from the
      local upload page — after two fixes: C6 firmware update at boot, image received whole before writing
- [ ] Eye check of the P4 screen (colours, warmth, touch comfort)
- [ ] Browser install of the P4 from the website (needs a person at the browser's port picker)
- [x] C6 coprocessor firmware installed at boot from the P4 image (the factory one carried no Internet)
- [x] PPA turns the image 180° (was the CPU), no permanent screenshot copy, faster warmth: lyric
      slides ~15 → ~20 fps (`docs/HARDWARE.md`, render speed)
- [ ] Hardware JPEG decoder: measured 2026-11-12, not worth it yet — a 480 px cover decodes in
      147 ms of ~750 ms (HTTP ~170, resampling big cover + thumbnail + full-screen backdrop ~430);
      library thumbnails are 70 px, bound by the companion's HTTP answer
- [ ] Bigger fonts on the P4, if daily use says the 1.25× scale of the 800×480 grid reads too small

## Wi-Fi setup (2026-11-11)

- [x] Setup page lists the networks the panel hears (tap to fill the name, signal, lock)
- [x] On-screen Wi-Fi setup: network list + password on a touch keyboard, from the setup screen and Settings
- [x] Fixed: the portal could not bind port 80 when opened with Wi-Fi up (the update page held it)
- [ ] Finger test of the on-screen flow (pick, type, connect)

## Music library (Waveshare P4 2026-11-11, CrowPanel 2026-11-13)

- [x] Search and browse Roon's library from the panel, play / queue / radio on the followed zone
      (own Roon browse session; `docs/ARCHITECTURE.md`)
- [x] Finger test on the P4 (2026-11-12): search, results and playback work
- [x] Text fields show a visible blinking green cursor while they wait for typing (v0.1.15; the
      theme's thin cursor did not blink when the field was focused by the code)
- [x] CrowPanel too (v0.1.17, +29 KB of flash, 91 %): library text and lists moved to PSRAM so its
      internal RAM stays flat while browsing (300 albums + thumbnails: 61 KB free throughout)
- [x] Cover view: the artist and album lines open that artist or that album in the library
      (v0.1.18; search + exact match, the results shown when the name is not one thing)
- [ ] Finger test on the CrowPanel, including the two new tappable lines

## VIEWE ESP32-P4 7" (third board, 2026-11-14)

- [x] UEP4S070H1024V600C-WB-C (JD9165, GT911, C6 Wi-Fi, CH340 serial, 16 MB flash) running the
      firmware: image, touch, Wi-Fi, portal, library, OTA
- [x] The P4 display layer is shared (`src/board/board_p4_mipi.cpp`) and the board is one pin header
      (`src/board/pins_p4_s070_wba.h`), every value taken from the vendor's own BSP
- [x] Root cause of a day of dark screen written down: two GPIO-switched panel supply rails nobody
      drove, reset on GPIO 22 (`docs/HARDWARE.md`); three earlier "pitfalls" were its symptoms
- [ ] Eye check (colours, warmth, orientation, touch comfort)
- [x] Published since v0.1.19: `tools/release.sh` builds and ships its three files, so a VIEWE
      updates over the air and from its own page like the others
- [x] Web installer carries it too (2026-11-15): the page **asks which screen is connected** and
      hands it that board's own `manifest-<env>.json`, instead of ESP Web Tools picking by chip —
      which cannot work once two boards share one, and would have left a screen dark
- [x] The published v0.1.19 notes say so too (corrected 2026-11-17): they had told people a VIEWE
      must be flashed from a computer first "because the browser installer chooses by chip", true
      when they were written and wrong a few hours later — and that paragraph is what the
      r/roonlabs post of 2026-11-15 sends people to

## Direct to the music server (2026-11-14)

- [x] Protocol library `r45635/tft-core-client` (discovery, framing, WebSocket, registry, zones,
      browse) with 159 host checks, four bugs caught before any hardware ran
- [x] `Source` seam in the firmware: the companion and the direct source behind one interface, the
      network task source-independent (`docs/ARCHITECTURE.md`)
- [x] Direct source on the VIEWE P4: pairing kept in NVS, zones and now playing pushed about once a
      second, covers over plain HTTP, library browse, volume and transport, healthy mark for OTA
- [x] Position clock told apart a polled reading from a pushed one (uncertainty 821 ms → 7 ms)
- [x] No lyrics come from the music server itself (checked, 2026-11-14), so lyrics are their own
      question: a companion found on the network, an LRCLIB-compatible server, or none
- [x] Flash cost on the ESP32-S3 measured: +46.4 KiB, image at 95.3 % of the slot — one image can
      carry both modes
- [x] The CrowPanel runs it too (2026-11-15): paired, zones, now playing, covers, library and the
      update check, with 51 KB of internal RAM free (43 KB low water) and no movement while 200
      albums and their thumbnails load — the list lives in PSRAM. Both thresholds met, so
      `-DSOURCE_ROON` is in the `crowpanel7` env as well and one image carries both sources
- [x] The library is public (MIT, v0.1.0) and **all three envs** carry the direct source
      (2026-11-15): every board can reach the music server by itself, and the companion is the
      option it is — the lyrics one. Direct is where this is going
- [x] Daily use in direct mode: all three panels have run it since v0.1.20 (2026-11-18). The two
      defects it surfaced are v0.1.21 (a pairing asked for at every boot) and v0.1.23 (no lyrics
      once the companion's desktop app quit) below
- [x] Lyrics in direct mode answered without a second Roon extension (2026-11-15): the companion
      gained `ROON_ENABLED=false` — a lyrics server that never pairs with Roon — and LRCLIB's own
      `GET /api/get`, so a panel given an address reaches it too (Docker Desktop has no host
      networking, so its announcement never leaves the container). Verified: a CrowPanel in direct
      mode took 41 synced lines from a companion paired with nothing
- [x] Fixed the intermittent "no lyrics": a Mac announces every interface, and the panel took
      whichever IPv4 came first — a self-assigned `169.254.x.x` half the time. Both discovery paths
      now walk the whole list and refuse link-local (`docs/ARCHITECTURE.md`)

## The clock face, and what has to be typed (2026-11-14)

- [x] The clock is a third swipe view as well as the idle screen, with the weather and a news
      ticker (hand-animated: LVGL caps a scrolling label at 10 s whatever the length)
- [x] The weather town is disambiguated (country, region or county after the name, most populated
      match) and says what it settled on or why it failed
- [x] One page per panel at `http://tft-panel-xxxx.local` for every typed setting, announced over
      mDNS with the panel's name, board, MAC and version
- [x] Code once, then a month-long cookie that the page, the Wi-Fi reset and `erase-all` revoke;
      refusals keep what was typed and say what was wrong; a save names what moved; an unsent field
      is left alone; a firmware upload still asks for a fresh code
- [x] The page checked from a phone (2026-11-15). Two things came out of it: the address
      QR covered the code the page then asks for, so it closes itself when the code appears
      (console `settings qr` replays it); and a feed that gives no headlines now says why on the
      page, as the weather already did
- [x] News checked end to end (2026-11-15): BBC and CBC, 1.7 s a feed, 8 headlines, the ticker
      readable. 🪤 cbc.ca never answered until the panel stopped calling itself `ESP32HTTPClient`
      (`docs/ARCHITECTURE.md`)
- [ ] Finger test of the clock view

## A remote, not a lyrics screen (positioning, 2026-11-15)

The direct mode made the panel usable with nothing else running, which changes what it is: a remote
nobody has to unlock, that happens to show lyrics — a bigger audience than lyrics alone. One repo,
one firmware, two modes; the README, the site landing and the guide's opening were rewritten to lead
with that, and lyrics became a section. What is still missing to be a credible remote:

- [x] The queue: what is next, play from any track, in both modes (`subscribe_queue` in
      `tft-core-client`, the companion's route); reorder and clear are still missing (neither offers them)
- [x] Zone grouping / ungrouping, in both modes, offered only where the server says outputs can group
- [x] Scrub on the progress bar: written in PR #2 (batch 2) and tried by finger on the VIEWE
      2026-11-17 — tap and drag both behave; it reaches main with that batch
- [x] Output standby: the music server offers none for HEOS players, so the panel speaks to the
      player itself (2026-12-08, below: *Hi-fi power*). The server's own standby / convenience
      switch for outputs that have one is not used yet.
- [x] First run should not ask "companion or direct": the panel can look for both and say what it
      found, so a newcomer never has to understand the project's history to hear music
      (`source auto`, the default on a new panel: music through the companion at once, the server
      once it accepts the panel; a panel updated from an earlier release keeps the companion it was using)

🪤 None of this fits the CrowPanel: it is at **97.98 % of its OTA slot, 41,040 B left** (v0.1.23).
These are P4 screens; the S3 stays the panel it already is — and the next thing added to it has to
pay for itself in bytes. The library PR above already costs the S3 **4,144 B** with no screen using
it, because the client's `tick()` and `handleReply()` link the new code in.

## Updates you can watch and trust, and a panel that looks alive (2026-11-15)

Found by using the thing: the Waveshare was stuck on a release older than direct mode, and nothing
would install.

- [x] **An image on trial proves itself** (90 s of Wi-Fi) instead of waiting for a server to answer.
      Until then a panel whose companion had gone away installed every update and rolled it back
      three minutes later, for ever — reporting success each time. Two silent rollbacks before
      anyone noticed
- [x] **A firmware sent from the panel's page shows on the panel**: the same full-screen picture as
      a download, counting up, the code leaving the screen as the first byte arrives. It drew
      nothing at all before — a frozen-looking panel at the one moment nobody must unplug it
- [x] **Every refusal takes that picture away again** and says why, in a sentence, while the browser
      keeps the hex. A bad checksum used to leave the panel on "Updating…" until it was unplugged
- [x] **Five bars of the mark dance while music plays**: two panels side by side, both playing, both
      looked idle — the only sign was the word "Playing" in 16 px grey in a corner
- [x] One task owns mDNS: the duplicate registration that failed at every boot is gone
- [x] The panel says where it comes from — its About row and both its pages link the project, and
      the upload page names the file this board takes and where the digests live
- [x] **v0.1.19 published**, three boards, and installed over the air from the public release on a
      panel to prove the whole path
- [ ] The update screen comes out turquoise on the Waveshare during an upload. The framebuffer
      reads black, so it is below the app; four explanations were disproved by experiment
      (`docs/HARDWARE.md`). **Kept**: it shows plainly that something is happening

## First outside contribution: PR #2 (2026-11-16)

Seek, a first run that picks its own source, French, queue + zone grouping, ECDSA-signed updates, a
GDMA render A/B, host tests and an SDL simulator of the real `src/app` screens — 4,669 lines in one
pull request, to be taken as **seven batches** instead: tooling and tests first, signed updates
last, each merged once its checklist has run on a board. The order and the reasons are the review
comment on the PR.

What a board still has to say, and nothing else is blocking:

- [x] Seek by finger on the VIEWE (2026-11-17): tap and drag on the progress bar both behave
- [x] Seek against the offset popup (2026-11-18, VIEWE): the drag seeks, the popup does not steal
      it. 🪤 The same drag on the CrowPanel and the Waveshare swipes between views instead — not a
      regression and not a conflict: seek lives in batch 2, so `main` has no `makeSeekable()` at
      all and those two boards were running firmware without the feature. Comparing a gesture
      across boards means putting the same build on them first
- [ ] Tap a queue row to play it
- [ ] Group and ungroup two real zones
- [ ] A signed install end to end — before any private key is compiled into a release, because a
      panel that ships with one stops accepting unsigned updates for good
- [ ] The render A/B on the CrowPanel: `flush cpu|dma|dma2`, watching for tearing and for a torn
      strip after a backdrop change; `cpu` stays the default until a measurement says otherwise

### Batch 2, seek: merged 2026-12-03 (v0.1.26)

The contributor's batches stopped after batch 1, so the maintainer took the rest from his fork,
one batch at a time, his commits cherry-picked with his authorship (`git cherry-pick -x`). Batch 2
is `bf9ac1b` + `7187370`: tap or drag the progress bar, a dot and a bright time while the finger
is down, nothing on a stopped zone. One conflict, in `docs/HARDWARE_TEST.md` (both sections kept).
- [x] Host tests (`test/test_seek_map`), all three boards build, the simulator draws `seek`.
      Flash: **+2,496 B** on the CrowPanel.
- [x] Direct mode on the VIEWE, zone paused (2026-12-03): console `seek <s>` (added for this) to
      1:00, 0:00, 4:26 and back; the CrowPanel, on its own connection to the Core, read the same
      positions, so the Core moved and not just the screen. The zone stayed paused.
- [x] By finger on the VIEWE (2026-12-03): tap, drag, and a drag starting on the bar does not
      switch views.
- [ ] Companion mode: not testable at home (the NAS companion runs with Roon off). The request
      matches the companion's `POST /api/roon/seek`.
- [ ] The same drag on the CrowPanel and the Waveshare, now that they carry the feature.

### Batch 3, first run: merged 2026-12-03 (v0.1.27)

`a8a40f8`, `81367c5`, `7a6da5a`, `32f2234`, `3cb2054`: `source auto`, the default of a new or reset
panel, looks for both. It took the better of the two answers to the review's question: music starts
through a companion at once and moves to the music server once the server accepts the panel; a
panel paired before goes straight to its server. A source chosen by hand never moves, and an
updated panel keeps the source it had. Conflicts in `src/main.cpp` (the `status` line keeps the
2026-11-19 rule: each mode prints its own credential, set or not, never its value) and the docs.
- [x] 45 host tests (`test/test_source_choice`, 16 cases), three boards, the simulator.
      Flash: **+4,928 B** on the CrowPanel (28,960 B left).
- [x] Found by testing next to the NAS companion: a companion announced on the network was taken
      as a music source on its announcement alone, and one running as a lyrics server only
      (`ROON_ENABLED=false`, what the docs suggest) answers `/api/roon/zones` with 503 - a new
      panel would have played nothing. It now counts once it hands over its zones (`32f114f`).
- [x] The `auto:` line said *music comes from it directly* while the server still waited for its
      approval, and stopped naming the lyrics-only companion as the source of the lyrics (`b875934`).
- [x] `docs/HARDWARE_TEST.md` "First run" on the VIEWE (2026-12-03): case 3 (server only: the
      hint, enabled in Roon, plays without a restart), case 5 (paired before: straight to the
      server), case 10 (an updated panel keeps its source).
- [ ] Cases 2, 4, 6, 8, 9 need a companion with Roon enabled (none at home): companion only,
      both never paired (the hand-over without restarting the track), server lost, memory with both
      clients alive (CrowPanel minimum above 30 KB), a hand choice that stays.

### Symbol fonts cut to what the panel draws (2026-12-03, from the contributor's `symbol-font-subset`)

Not one of the seven batches, and the most valuable left in his fork: LVGL's Montserrat faces cost
72,712 B to supply 17 symbol glyphs. `43c008a`, `6ee936f`, `90ad089` keep only the symbols listed
in `tools/fonts/symbols.txt`, byte for byte under the same names, with LVGL's and Font Awesome's
licences, and `tools/fonts/check_symbols.py` fails the build when the code draws a symbol the
list lacks. Conflicts in `include/lv_conf.h` and `platformio.ini`.
- [x] **CrowPanel: 2,002,768 → 1,941,776 B, 60,992 B back (89,840 B left).**
- [x] His commit gave the larger symbol sizes to the Waveshare only - the VIEWE regression of
      2026-11-21 again. Fixed in a commit of its own: both P4 boards.
- [x] The simulator draws 34 screens, both sizes, **pixel-identical** to `main` (every view,
      controls, volume, offset, zones, seek, update, setup, pairing hint, library, Wi-Fi).
- [x] VIEWE, real board: the controls bar draws every icon at its large size.
- [ ] A glance at the CrowPanel and the Waveshare once they carry it.

### Batch 5, queue and zone grouping (2026-12-04)

`747a734`, `35262b6`, `98c33f5`, `6b7cca6`, `27cc802`: a note button in the controls bar opens the
followed zone's queue (tap a track to play from it), and the zone picker groups a zone with the
followed one or splits a group, in both modes, offering only what the server says can group. The
fork's branch sat on top of batch 4 (French), which is not taken: every `tr()` went back to the
English the first commit had, and the strings file was dropped. Its library pin (a commit of the
contributor's fork) gave way to `tft-core-client` `v0.1.2`, already on `main`: the same API, plus
the registration fix. The symbol fonts were regenerated with `AUDIO` added; the glyph data is
byte-identical to his.
- [x] 56 host tests (`test/test_queue`, `test/test_zone_group` new), three boards, the simulator
      (`queue`, `zones`, `controls` at both sizes). Flash: **+23,328 B** on the CrowPanel
      (1,941,776 → 1,965,104 B), then **+3,200 B** for the group volume (1,968,304 B, 63,312 B left).
- [x] VIEWE, direct mode (2026-12-04): the note button opens the Denon's queue, *Now playing* and
      *Up next* with covers, scrolls and closes; no `[queue]` error, internal heap 197 KB (min 135)
      after it.
- [ ] The rest of `docs/HARDWARE_TEST.md` "Queue and zone grouping", direct mode (no companion with
      the music server enabled at home): playing from the queue and grouping real zones change what
      is heard, so with the owner, when nobody is listening.
- [x] Found on the first real group (Denon 150 R + Denon Home 250, 2026-12-04): the server
      renames a zone it groups or splits, so the followed zone seemed to vanish and the panel fell
      back to whatever played. It now follows the zone that holds its outputs, and moves the pin.
- [x] Volume in a group, decided the same evening: as the server's own app. The popup shows one
      row per output - its name, its value in its own unit, its own slider (or - / + for an
      incremental output) and its own mute; past three rows it scrolls. The bar's - / + still step
      every output in its own scale; the bar's number is the followed output's alone (a first cut
      added "+1" for the others, which read as arithmetic on the glass - the zone's name says it),
      and *muted* only for that one. `ui::volview` (`src/app/volume_view.h`, 5 host
      tests) decides the texts and the slider scale; the commands carry the output id in
      `Command::arg` (empty = every output, as before). The one-output popup draws pixel for
      pixel as before (`volume` in the simulator); `volume-group` is the new showcase screen.
- Cosmetic: on the CrowPanel the extra button leaves the zone button less room; a name like
  *Living Room* is cut, *Denon 150 R* fits.

### Sleep timer (2026-12-04, v0.1.30)

Asked for at the dinner table the evening the group played: *stop the music in a while, or once
the song ends*. `net::sleeptimer::Timer` (`src/net/sleep_timer.h`, pure, 6 host tests) is ticked
by the net task: 15-90 min from Settings (or `timer <min> [now|song]`), a hold on play/pause
opens the settings, the header says *pause in N min* / *pause after this song*. The volume eases
down over the last 30 s on every output with an absolute volume (levels kept at the first step,
sent every 2 s), the zone is paused, the levels come back 2.5 s later so the morning does not
start loud. *Let the song finish first* is a saved preference; the timer itself is not.
- [x] Host tests, three boards, the simulator (`settings` shows the row). Flash: **+4,720 B** on
      the CrowPanel (1,973,024 B, 58,592 B left).
- [x] VIEWE (2026-12-04, zone paused for dinner): `timer 1 now` → `status` and the header say
      *pause in 1 min*; at the minute the timer ends without a pause (case 5), nothing sent.
- [x] VIEWE, zone playing at 10 % (2026-12-04): case 1 (`timer 1 now`: 15 fade steps from 100 %
      to 6 % over 30 s on 4 outputs, `control pause ok`, levels back 2.5 s later), case 3
      (`timer off` at 67 %: levels back at once), case 2 (`timer 1 song`: *pausing after this
      song* at the minute, the fade over the song's last 30 s, the pause as the next one began,
      levels back). Case 4 (the settings row, the hold on play/pause) not yet by finger.

### Sleep timer: its own page, a ring in the header, the screen off with the music (2026-12-05)

The follow-ups the owner picked after trying it. A small ring at the header's right (the minutes
left inside, the arc emptying; faint while the controls are up, to start one) opens the timer's
page: a big ring, 15/30/45/60/90, *Let the song finish first* (it now changes the running timer
too), *+15 min* and *Stop*. The page replaced the dropdown and switch in Settings (a row with
*Open*), and a hold on play/pause opens it. *+15 min* counts from the planned end, or from now
once the time is up (waiting for the song, or fading — the fade is undone): `Timer::extend` (3
more host tests), console `timer +<min>`. When the timer's pause goes out the screen turns off
with it (even with *Screen off* on never), until a touch or the music playing again. *No light*
(the owner's "fall asleep without the light", a saved preference `timer_dark`, console `timer
dark on|off`): while a timer runs, the screen is black 10 s after the last touch, and once black
only a touch lights it (the timer's end must not wake anyone).
- [x] Host tests, the simulator (`show sleep`, `show sleep-page`), three boards.
Then the follow-ups proposed after it and picked by the owner (a longer fade, 5 or 10 min, was
built and then dropped by him: 30 s is enough): the volumes put back **checked** (3 s later, sent again up to 3 times, a red line if one never comes back) and
**kept in flash** from the first fade step, so a restart mid-fade still restores them once the zone
is quiet; the **last duration remembered** (outlined on the page, a hold on the header's ring or
`timer again` starts it); and a **night screen** (Settings, `night <hour>|off`): from that hour to
7:00 the awake screen is at most 25 % and at least 80 % warm. `status` prints all four.
*No light* is now on by default (the owner: "simply leave it on"). Then the **wake-up**, the
timer's morning half: an hour, minutes and days (every day, Mon-Fri, weekends), a page of its own
(Settings, or *Wake-up* on the timer's page), console `wake HH:MM [daily|weekdays|weekends]|on|
off|now`. `net::wake` (`src/net/wake_alarm.h`, pure, 5 host tests) rings once a day, up to 5 min
late, never without a clock; the net task sets each absolute output to 15 % of its usual level,
plays, and climbs back over 2 min. A pause ends it with the usual level put back, a hand on the
volume ends it where the hand left it; the usual levels are kept in flash like the timer's. The
idle clock shows *wake-up 7:30* when it rings within a day. Then, at the owner's word ("which zone,
and easy to cancel"): the wake-up has **its own zone** (chosen on its page, else the one followed
when it is turned on; found again by name after a regroup, `wake::findZone`, 1 more host test),
followed for the time it rings and the pin put back after; **Skip the next one**; and a *Good
morning* banner with **Stop** (pause first, the usual volume 2.5 s later). Then the two picked
next: **its music by name** (`wake music <name>|none`, typed on its page): at the ring
`lib::playByName` searches it and runs Play Now (Shuffle / Start Radio for an artist) on the first
of Playlists, Albums, Artists, Tracks holding the same title, else one containing it; nothing
found, what the zone had. Browse keys do not survive a session, hence a name, not a saved item.
And the **sunrise**: over the 10 min before it rings (`wake::msToRing` / `sunrise`, host-tested)
the screen comes out of the night, warm, 1 % up to the awake level, on the idle clock - the one
light allowed through a *No light* night.
- [ ] VIEWE: `HARDWARE_TEST.md` "Sleep timer" cases 1, 4, 6-11.

Two design questions from the review, both decided on 2026-11-18:

- **Batch 3, the first run: the grace delay becomes symmetric.** `choose()` let a music server win
  immediately while a companion waited `GRACE_MS`, which is backwards — direct mode cannot play
  anything until someone enables the extension in Roon, so the panel was picking the source that
  needs a human and making the user wait on the one that would have played. Both sources now wait
  the same grace. Preferring the companion and moving to direct once the pairing is approved would
  be better still; the symmetric delay is the cheap half of it, and at least it is not backwards.
- **Batch 5, queue and grouping: through `tft-core-client` first.** Both features go through the
  companion only, so they would land dark in direct mode — which is what a new panel chooses and
  what all three test panels run. `subscribe_queue` and grouping go into the library, and
  then both modes gain them. The detour is accepted rather than merging a companion-only version.

### Clock face menu, wake-up in words (2026-12-06)

From a week of use: on the *Clock* view the controls bar read dimmer than on the other views and
the headlines scrolled across it (the face was built after the bar, so its veil sat on top); it is
now below the bar, and the headlines and track line step aside while the bar is up. The wake-up's
*Mon-Fri* was read as "once": the days are now *Once* (rings the next time the hour comes, then
turns itself off), *Every day*, *Weekdays*, *Weekends*, and a line at the top of the page says when
it rings next or that it is off (`net::wake::daysToRing`, host-tested).
- [x] Simulator (`clock-controls`, `wake`), host tests.
- [ ] `docs/HARDWARE_TEST.md` *Clock face and wake-up page* on a panel.

Then: "I set a wake-up but nothing shows it is on." A bell and the wake-up's time now sit in the
header, faint, whenever one is set to ring (left of the sleep timer's ring; a tap opens the page).
`LV_SYMBOL_BELL` joined `tools/fonts/symbols.txt`.
And the reason it showed nothing: the time was set, the switch left off (its off state reads
faintly). Picking a time or days now turns the wake-up on, as a phone alarm does; the switch only
turns it off.
🪤 The first real ring (VIEWE, 16:50) showed *Once* saved as *Every day*: `settings::setWake`
replaced any days without a weekday bit by every day, and Once has none. v0.1.33 shipped that;
`net::wake::savedDays` (host-tested) keeps Once.

### Sleep timer: the ring turns with a finger (2026-12-06)

Asked for once the page was in use: set the timer by turning the circle, like a kitchen timer.
The page's ring is now LVGL's own arc with its knob: once round is 2 hours, 5-minute steps, the
number follows the finger and the release starts the timer (0 stops it); a touch that does not
move it changes nothing, and the middle of the ring does not take touches. While a timer runs the
ring shows the minutes left on that 2-hour face instead of the share of the duration left.
Faint dots inside the band mark 15, 30, 60 and 90 minutes, so the duration reads while turning
(dots, not ticks: `LV_USE_LINE` is off since the flash study).
- [x] Simulator (`sleep-page`), three boards, host tests.
- [ ] `docs/HARDWARE_TEST.md` *Sleep timer dial* on a real panel (a finger on glass).

### Flash headroom on the CrowPanel (study 2026-12-06)

The CrowPanel was the board deciding what the firmware could still grow: 24,688 B left in its
2,031,616 B OTA slot (98.8 %) with the sleep timer and wake-up of PR #4. Every cut below was
measured by building it, not estimated from the link map; the partition table stays as it is, so
it all reaches the panels by OTA.

**Step 1 — LVGL cut to what the panel draws** (`include/lv_conf.h`, every board).
- [x] Widgets never created (scale, chart, table, menu, calendar, LED, spinbox, tabview, checkbox,
      list, window, spinner, span, tileview, line, animated image, image button) and draw formats
      for other displays (RGB565 swapped, XRGB8888, premultiplied ARGB8888, L8, AL88, I1).
      🪤 RGB888 stays: LVGL draws gradients from it; without it the test card's grey ramp vanished.
- [x] CrowPanel 1,973,776 → 1,892,640 B (**−81,136 B**), Waveshare −79,856 B, VIEWE −79,808 B.
- [x] The simulator draws all 26 screens of `main` at both sizes **byte-identical** (52 pictures),
      and the 30 screens of PR #4 too (60 pictures).
- [x] VIEWE, real board (2026-12-06, framebuffer read over Wi-Fi): cover backdrop and thumbnail,
      colour test card with its grey ramp, Wi-Fi password keyboard as before; both setup QR codes
      decode (`WIFI:T:WPA;S:…` and `http://192.168.4.1/`).
- [ ] A glance at the CrowPanel and the Waveshare once they carry it.

**Step 2 — framework trims, CrowPanel only** (`custom_sdkconfig`; −118,400 B measured, ~224 KB
left with step 1). Silent assertions (no file:line in an abort message; the backtrace and the
coredump stay), no mbedTLS or ESP-IDF error strings, TLS client only (both of the panel's servers
are plain HTTP on port 80: the portal and the settings page), no Wi-Fi FTM, NAPT or Enterprise,
no Camellia, ARIA, EC-JPAKE or rare curves (P-256, P-384, P-521, X25519 kept).
- [x] The CrowPanel's board errors print the hex code next to `esp_err_to_name()` (it reads
      *UNKNOWN ERROR* without the lookup table).
- [x] With PR #4 and step 1 merged: CrowPanel **1,807,600 B, 224,016 B left** (89 % of the slot).
- [x] CrowPanel, 2026-12-06 (flash backed up, then USB): Wi-Fi joins and holds; weather and
      `ota check` (GitHub) answer over HTTPS; the settings page answers; the same image uploaded
      through it restarts and logs *confirmed working, rollback cancelled* 90 s later; direct mode
      follows its zone; `portal` brings its access point up. LRCLIB, the public lyrics server,
      GitHub and Open-Meteo all sign with P-256, which stays.
- [ ] Left for the maintainer: the portal page from a phone, an `https://` lyrics answer on a
      song the companion lacks, companion mode, and `status` after 24 h.
      🪤 The one failure rollback cannot catch: HTTPS broken while Wi-Fi holds. Then the panel
      can no longer fetch the next image from GitHub, so `ota check` and an upload through the
      settings page (plain HTTP, the way back without a cable) are proved before any release.

**Rejected**, so they are not proposed again: WPA3 off (~15 KB; WPA3-only networks could not
join), IPv6 off (~20 KB; Arduino 3.x and mDNS use it), no C++ exceptions (~43 KB of `.eh_frame`;
framework-wide, an allocation failure would abort silently), newlib nano printf (~25 KB; breaks
*-23.5 dB*), a new partition table (one slot could gain 64 KB at most, and every panel would
need a USB flash).

### Hi-fi power (2026-12-08)

Asked by the owner: his Denon DNP-2000NE drives a PMA-1700NE through the IR control cable, and the
HEOS app switches both off together - the music server cannot (no standby for that output) and the
player's telnet `PWSTANDBY` puts the player alone in standby. Found on the player's UPnP
description (port 60006): the `ACT` service's `SetDevicePowerState` and `SetExternalPowerState`,
with the amplifier's type and control read from `GetExternalDeviceProfile` (here *HIFI*,
*HIFI_EXTERNAL*). Off = amplifier then player; on = player, then the amplifier 4 s later.
`src/net/hifi.h` (protocol, links, matching by name; 12 host tests) and `src/net/hifi_power.cpp`
(mDNS `_heos-audio._tcp`, the requests, the power states while the zone list is open).
- [x] The zone list's power button; *Then turn the hi-fi off* on the sleep timer page; the
      wake-up switches a system in standby on and waits 10 s; a select per zone on the panel's
      page; console `zones`, `hifi [scan|link|unlink|on|off]`, `timer hifi on|off`.
- [x] VIEWE (2026-12-08): 5 players found; `hifi off` / `hifi on` switched the DNP-2000NE and
      its amplifier off and on again; the zone stays listed by the music server while the player
      is off (so the wake-up need not wait for it to come back); a link saved from the page.
- [x] Flash: **+27,168 B** on the CrowPanel (1,811,904 -> 1,839,072 B, ~192 KB left): the page
      ~5 KB, the UI ~4 KB, the console ~3.5 KB, the strings ~2.3 KB, the rest the network side.
- [x] v0.1.36: the CrowPanel's first scan after boot heard 2 of 5 players (Wi-Fi just up), so the
      DNP had no power button there until the next scan, 10 min later. Scans now merge into what
      was heard before (a player is forgotten after 3 scans in a row miss it), wait 3 s instead
      of 2, and a second one runs a minute after the first. VIEWE: 5 heard at +5 s and at +65 s.
- [x] Wake-up volume (2026-12-09): the volume at the ring is whatever was left the night before (or
      what a player switched on comes back at), so the rise no longer climbs to it. It starts at
      the floor and climbs over 1 min (was 15 % over 2 min) to a **wake level** remembered per
      output (NVS `wake_levels`; the first wake-up takes the volume found); a hand on the volume
      during the rise or the 2 min after it sets that level. Stop and a pause during the rise
      still put the usual level back. `wake level [reset]`; `wake_alarm.h` helpers, 2 host tests.
      Flash: **+3,568 B** on the CrowPanel (1,840,416 -> 1,843,984 B).
- [x] VIEWE (2026-12-09, `wake now` on the Denon 150 R): rose 0 -> 10, a `-` at 30 s stopped it at
      4 and kept 4; volume set to 12, the next ring rose 0 -> 4 (`usual 12.0`), *Stop* put 12 back.
      The first try found three bugs, fixed: a report with no volume in it (the server sends one
      as a track loads) read as 0 and was taken for a hand, saving 0 as the wake level; a single
      `-` during the rise was lost under the next step (the panel's own volume commands now count
      as a hand for sure); and a day rang once, so a time changed after that day's ring stayed
      silent (the alarm now keys on the day and the minute). `status` prints each output's volume.
- [x] The wake-up page shows the wake level of its zone (*Up to 4: forget*, "+1" for a group); a
      tap forgets it. `ota install` checks for a release first: it used to trust the last check,
      and said "no newer release" for 25 min after v0.1.37 was published (an `ota check` fixed it).
- [ ] `docs/HARDWARE_TEST.md` *Hi-fi power* steps 4-6 (the button, sleep timer end, wake-up).
- [ ] `docs/images/zones.png` and `sleep-timer.png` from the next release's showcase (the
      simulator already draws the power buttons and the new row).

### CI that checks what a reviewer would (2026-12-08)

`.github/workflows/build.yml` built the three boards and nothing else. It now runs three jobs side
by side: the host tests (`pio test -e native` and the three tool tests), the simulator at both sizes
drawing every showcase screen (the PNGs are a run artifact for 14 days: showcase data only), and
the three boards. Each `firmware.bin` is measured against the app slot of its partition table
(`tools/ci_sizes.py`, host-tested); the run summary shows the table and, on a pull request, the
change against the last green build of `main`. It fails when an image no longer fits its slot and
warns when the CrowPanel has under 64 KB left. PlatformIO is pinned to 6.2.0 (`--upgrade` could
have pulled the 6.2.0.post1 that uninstalls the platform). A new push to a pull request cancels the
run of the previous one.
- [x] Same day: a pull request's simulator pictures are compared with main's, pixel for pixel
      (the simulator draws byte-identical pictures run after run); the summary lists what changed
      and the `simulator-changes` artifact shows before | after | changed pixels in magenta
      (`tools/ci_screens.py`, host-tested). Informative, never fails the build.
- [x] Same day: releases are built by CI. `tools/release.sh` tags; `release.yml` builds the three
      boards (`tools/build-release.sh`, shared with the Mac) into a **draft** release, invisible to
      the panels; the script then publishes it and the website. `--draft` stops before publishing
      so the CI-built image can be uploaded to a panel first.
- [ ] The first CI-built release: `--draft`, its image on a panel through the upload page, then
      `--publish`.
- [x] `main` requires the three CI jobs (tests, simulator, firmware) before a pull request merges.

### Batch 1, tooling and tests: PR #3, merged 2026-11-18

The first batch arrived as its own pull request: host tests, an SDL simulator of the real
`src/app` screens, the VIEWE backup read in pieces, and `docs/HARDWARE_TEST.md` — the checklist a
maintainer runs on each board. Both macOS fixes the review asked for are in it (the signature
suite in an environment of its own; `-std=gnu++17` on the simulator), and CI builds all three
boards.

Re-checked here, not taken on trust: 11 host suites green on this Mac, the simulator renders all
ten screens at both sizes, and `settings.png` comes out pixel-identical to the committed
showcase picture.

- [x] `docs/HARDWARE_TEST.md` run end to end on the Waveshare (2026-11-18): backup, flash,
      Internet, companion, direct, update and rollback all pass; results on the PR
- [x] The four steps a console cannot do, on the Waveshare (2026-11-18): colour bars and the four
      corners by eye and finger, lyrics timing on a real song, and the three `[ui] scroll:` lines.
      **11 of 11.** Four findings came out of running it, all now in the checklist itself: step 3
      cannot be done remotely, step 8 asked for a `lead` value on the strength of one song, step 9's
      references were derived and wrong, and the CrowPanel needed the VIEWE's chunked read to have
      a backup at all
- [x] The showcase pictures were stale and one came from a dirty tree (2026-11-18): twelve of
      nineteen differed, all inside the status corner the simulator had pointed at, and
      `update-confirm.png` advertised `v0.1.18-30-ge716008-dirty` in a public repository. Reshot on
      the CrowPanel, `docs/media` rebuilt from them and the site republished. Six came out
      byte-identical, so the comparison is now a regression test rather than a false alarm
- [x] The review's last open question — the three simulator screens that did not match the
      pictures — investigated 2026-11-18 rather than papered over. Two causes, one behind the
      other. The pictures predated the change that replaced the word "Playing" with the five-bar
      equaliser (`g_eq`), which is the 530-pixel difference; reshooting removed it. What is left,
      216-249 pixels in the same corner, is the **animation's phase**: two independent captures
      catch the bars at different heights, and `lyrics`, `cover` and `clock` are precisely the
      three screens that carry it — `library` and `settings` come out pixel-identical. Nothing is
      wrong with the renderer. To make all five screens a usable regression test, the equaliser
      has to be frozen during a showcase capture the way the news ticker already is; until then,
      compare only the two screens without it
- [x] The OTA self-proof message printed once instead of on every loop (2026-11-18): under the
      rollback test build it filled the log with 8,376 identical lines in the three minutes that
      matter, which is exactly when someone is reading it

## The instruction that was not true (2026-11-20, v0.1.21)

- [x] **A paired panel asked, at every boot, to be enabled in the server it was already paired
      with.** The first explanation written down was that the server answered the registration
      later than the 2.5 s the client allowed. It was wrong, and wrong in the direction that stops
      you looking: the server answers in **43 ms**. The wait itself was the defect — it was
      implemented with the pump that also serves synchronous calls, and that pump returns as soon
      as the flag of the *previous* reply is set, which it still was. So the wait ended on its
      first line and every connection passed through "needs approval".
      Fixed in tft-core-client **v0.1.1** (a real loop, 2.5 s without a saved token and 15 s with
      one) and pinned by the three environments. 🪤 A timeout whose flag is not reset is not a
      timeout; and a state the user reads deserves a test that waits — the library now has a fake
      server that answers late, which fails on the old code.
- [x] The user guide answers the question this produced on the way: *the panel says Paused while
      music is playing*. It shows what the music server knows, and AirPlay, Spotify Connect or an
      input on the amplifier are invisible to it.
- [x] Rollback proved on the VIEWE (2026-11-20), the last console step never run on that board: a
      build that never reports itself healthy, three minutes, `never got healthy: restarting into
      the previous one`, back on the previous image with no `first boot` line.

## Icons a size too small on one board (2026-11-21, v0.1.22)

- [x] **The VIEWE drew every icon one step below the text beside it.** Both P4 boards are
      1024 x 600 and scale the 800 x 480 design by 1.25, but the larger Montserrat symbol faces
      (18/24/36) were enabled in `include/lv_conf.h` for the Waveshare alone, so the VIEWE fell
      back to the CrowPanel's 14/20/28. The gate now names both boards. 🪤 Adding a board means
      adding its define there as well as its `pins_*.h`: nothing warns, the icons simply come out
      small. Cost on the VIEWE: 105 KB of a 6 MB slot (34.9 % used). Checked on the glass with
      `demo` + `show controls` + a screenshot over Wi-Fi, not by reasoning.

## Lyrics that survive the laptop: the ladder (2026-11-21, v0.1.23)

- [x] **The lyrics setting was a switch and is now a ladder.** A panel in direct mode asked either
      a companion found over mDNS or one typed address, never both. On 2026-11-21 the companion was
      the desktop app on a laptop that had simply quit, a local LRCLIB mirror was alive and
      unasked, and three panels showed a blank space under the cover with the reason on a serial
      cable nobody had attached. Now (`src/net/lyrics_ladder.h`, host-tested, 8 cases): a companion
      on the network first, else the **fallback lyrics server** typed on the page, else nothing —
      said on the screen with the panel's own address, said on the page under the field, and looked
      for again **once a minute** for as long as the song lasts, so a companion that starts shows
      words without a track change (measured: words 40 s after `node src/server.js`, no track line
      in between). Changing the setting anywhere (console, page, settings screen) asks again at once.
- [x] **One resolver for every client.** The companion's mDNS TXT record carries `api=get` and
      `version` since its v0.7.1 (released the same day); the panel reads them and asks LRCLIB's
      `/api/get`, which the companion answers from the player's own chain (local `.lrc`, tags,
      *Wrong lyrics*, per-track offset — now applied on the panel), instead of the bare
      `/api/lrclib/lookup`. An older companion is still asked the old way. The page shows
      "Asking the companion v0.7.1 on <host>". The companion's "Asked by your screens" card saw the
      panel's request on the first try.
- [x] 🪤 The search result is kept a minute whether or not a companion was found: before, only a
      hit was memoised, so a panel with no companion paid a 3 s blocking mDNS query on every lookup
      and retry. `forgetDiscovered()` is now a flag the net task honours, not a `String` written
      from three tasks.
- [x] Flash: the ladder costs **+5,088 B** on the CrowPanel; the published v0.1.23 image is 1,990,576 B —
      **97.98 % of the slot, 41,040 B left**.
      The first cut used `std::string` in the ladder and cost 1,168 B more: it was the only use of
      that class in the image, so the header is templated on the string type (Arduino `String` on
      the board, `std::string` in the test). The rest is mostly the sentences on the page and the
      `status` line — words that say what is wrong are worth their bytes here.
- [x] Installed over the air from the public release on all three panels (checked 2026-11-23), each
      with a fallback server typed, so a companion that goes away no longer blanks the words.

## A token the lyrics server refuses (2026-11-29, v0.1.24)

TFT-LYRICS-API, TextFromTrack's copy of the LRCLIB database, will take a free personal
TextFromTrack token, with a daily quota. A panel already sends a token to its fallback server, so
it needs no new setting. What it lacked was words: a refused token and a spent quota both showed
as a bare *HTTP 401* / *HTTP 429*, and both were asked again three times a minute apart, for an
answer that cannot change before the next song.
- [x] `ladder::refusal()` (host-tested): 401 *token refused - check the lyrics token on this
      panel's page*, 403 *token not allowed lyrics - check your account*, 429 *daily lyrics limit
      reached*; none of the three is retried before the next song. 5xx and network errors keep the
      bare code and the usual retries (a token check briefly down answers 503).
- [x] Flash: **+384 B** on the CrowPanel (1,994,704 → 1,995,088 B).
- [ ] On a board: `docs/HARDWARE_TEST.md`, "A refused token or a spent quota says so".
- [x] Docs for TFT-LYRICS-API with a personal token (README, user guide, architecture): its token
      check went live 2026-11-30 (tft-lyrics-api `docs/CLIENT-SPEC.md`, "Rollout 2", row #3).
- [x] A real panel with only a token (no companion on its network) showing lyrics, confirmed in
      the service's log (VIEWE, 2026-11-30).
- [x] That test found a bug older than the token: over HTTPS from the Internet, 2 of 4 lyrics
      answers ended in *IncompleteInput* though the server had sent every byte.
      `NetworkClientSecure::read()` answers -1 whenever no decrypted byte is waiting, and the
      stream reader ArduinoJson uses stops at the first -1, so a gap between two TLS records ended
      the parse. On the LAN the whole answer is already there, which is why the companion and the
      mirror never showed it. `net::PatientReader` (`src/net/http_reader.h`) waits while the
      connection is open; it now reads the lyrics, the companion and the weather/news answers.
      Re-tested 2026-12-01: 16 of 16 answers whole, matched by 16 × 200 in the service's log.
      Flash: **−176 B** on the CrowPanel.
- [x] Console `control play|pause|playpause|next|previous`: the transport buttons, so a test run
      from a shell can resume a zone and skip songs.


## A swipe that holds on a song without lyrics (2026-12-03, v0.1.25)

With the clock as the saved view, a swipe to the lyrics or the cover on a song with no lyrics went
straight back to the clock: the per-song choice was recorded, then ignored because a saved clock
was checked first. Seen on the Waveshare right after its update to v0.1.24 (it cleared once the
panel had a track again, so the exact trigger that evening is not proven).
- [x] The choice is now `ui::viewchoice::wanted()` (`src/app/view_choice.h`), pure and host-tested
      (`test/test_view_choice`, 5 cases): a swipe on this song holds until the song changes,
      whatever was saved. Flash: **+16 B** on the CrowPanel.
- [ ] On a board: clock saved, a song with no lyrics, swipe left twice - each view stays.
- v0.1.24 also carried [tft-core-client](https://github.com/r45635/tft-core-client) v0.1.2 (queue
  subscription and output grouping in the library; the panel does not use them yet), bumped
  inside a docs commit and missing from its release notes - added there 2026-12-03.


## The hi-fi as the source: HEOS (2026-12-14, branch `source-heos`)

Spotify through its Web API was studied and set aside the same day (Spotify's Personal tier is 5
Premium users per Client ID, its redirect rules refuse a LAN page, and its Developer Policy of
2027-01-07 forbids integrating its content with lyrics from elsewhere: the product's pitch).
The panel's documented blind spot (*Paused* while Spotify Connect plays into the Denon) has a
cheaper door: the player itself. A HEOS player answers a CLI socket (port 1255) with what it
plays, whoever sends it, pushes state, track and position as events, and takes play/pause/next/
previous/volume. No account, token, quota or policy: the panel talks to a box on the LAN it
already finds for the hi-fi power feature.
- [x] `src/net/heos.h`: the protocol, pure, host-tested (`test/test_heos`, 6 cases).
- [x] `src/net/source_heos.*` behind `Source`, built on all three boards (`-DSOURCE_HEOS`; the CrowPanel since 2026-12-15);
      `source heos` on the console, the page, the portal and the settings screen; covers over
      HTTPS (the player hands over its service's CDN address); the companion token no longer
      leaves the LAN with a cover request.
- [x] Read from the Mac first (a read-only probe of the DNP-2000NE, `scripts` in the session):
      `_heos-audio._tcp` announces port 10101, the CLI is on 1255 whatever it says; progress
      events every 5 s in whole seconds; `type` says "station" for a Spotify song too; a track
      change brings `player_now_playing_changed` and, in the same instant, the progress with
      position 0 and the length; a player's own inputs come as sid 1027 with no artist.
- [x] On the Waveshare, read-only (2026-12-14): follows the playing player, cover, synced
      lyrics from the companion, the position within ~1.2 s. A track seen at start is held up to
      6 s for its length (one progress period), so it is published once, not twice.
- [x] Transport and volume from the panel, a Spotify Connect stream with its https cover:
      Waveshare 2026-12-15.
- [x] A player in network standby (2026-12-15, the DNP-2000NE with its ACT power OFF, read from
      the Mac): its CLI answers at once, lists every player with state, track and volume, and
      relays the other players' progress events. Any player can carry the socket; the panel
      needs no awake one.
- [ ] Still a board's to prove: pause/resume from the phone, the VIEWE.
- [x] `auto` follows the hi-fi while a player plays and the music source does not (5 s), back
      to the server as soon as it plays, or a minute after the hi-fi stopped; a hi-fi alone on
      the network is followed as it is (2026-12-15, 7 host tests). Behind another source the
      HEOS socket is opened to a player the hi-fi power scan already knows (no mDNS query of its
      own) and only its events are read. Waveshare 2026-12-15: the hand-over, the Spotify cover
      (https, 640 px: the decoder's limit raised to 1024), next/pause/play and volume from the
      panel; the way back seen the same morning (Roon at once, Spotify stopped after the minute).
- [x] The zone list shows both sides (now *Music server*, *Other sources*); a zone of the
      other side moves the panel there and holds it until the side left starts playing again
      (2026-12-15, 3 host tests, console `zone pick <name>`; Waveshare: both ways while the
      hi-fi played, the server's pin kept).
- [x] The TV and the music server's own stream (branch `heos-inputs-and-roon`, 2026-12-15):
      a soundbar on HDMI made `auto` follow the TV, and a Roon zone on a Denon Home 150 was offered
      again as a hi-fi player, whose play stopped Roon's stream. Inputs now count only with
      *Follow the TV on the hi-fi* (off by default, console `hifi inputs on|off`); the server's
      stream on a player is recognised by its title (`heos::fromServer`) and left out; the other
      side is headed *Other sources* with each player's service. `status` gains the uptime and why
      the chip last started.
- [ ] Watch `auto` hand over to the soundbar with the setting on and the server paused.
- [x] Wake-up radio (branch `wake-radio`, 2026-12-15): an internet radio URL (`wake radio`, the
      page's *Wake-up radio*) played with `browse/play_stream` on a HEOS player (no HEOS account
      needed; Favorites and presets answer "User not logged in" on these players), for a wake-up
      on a player and as the backup of a silent music-server wake-up on its linked player
      (`wake::backupDue`, once, `auto` only). The wake-up's zone list shows both sides.
      CrowPanel image 1,892,656 B (+6.5 KB), 138,960 B left.
- [x] Heard on the Waveshare, 2026-12-16 (`HARDWARE_TEST.md` *Wake-up radio*), once a stopped HEOS
      player is published with its volume: v0.1.41 gave up on it (`the zone did not answer`).
- [ ] The backup on a board (needs `hifi link Denon 150 R = DH150-R`), and a radio's own title in
      place of the player's "Url Stream".
- [x] The CrowPanel, on since 2026-12-15: the image grows by 23,888 B (`source_heos.cpp.o`
      20,220 B), from 1,857,264 to 1,881,152 B of the 2,031,616 B slot, 150,464 B left.

## Menus, zones and the sleep: a code audit (2026-12-13)

Reported on a panel (which one is not known): swipes misbehaving between menus, music that could
not be moved onto a speaker, a library that played nothing after a group then an ungroup, and a
screen that never slept on a menu. Audited from the code; what the audit proved, and what it did:
- [x] A horizontal drag inside a popup (volume slider, sleep page...) bubbled up to the screen and
      swiped the view behind, cutting the drag: gestures and the long press now stop at any open
      menu or popup (`overlayOpen()`).
- [x] A zone with nothing loaded kept the outputs and the Play/Next flags of the zone followed
      before: the volume bar drove the previous room, and a wake-up on another zone would have
      set the levels of the wrong outputs. `publishIdle` now carries the zone's own outputs
      (direct: from the server; companion: from `/zones`), and Play is enabled when the server
      allows it.
- [x] The followed zone is chosen by `src/net/zone_pick.h` (host test `test/test_zone_pick`,
      10 cases): after a group change the successor is looked for during 10 s, so a removal and
      an addition sent in two messages no longer lose the pin; a paused zone is kept 5 min before
      auto mode follows another room that plays.
- [x] A menu left open closes after 2 min without a touch, so the screen dims and goes off as
      usual (an update, the wake-up's ring and a code the page waits for still hold it).
- [x] The code, update and wake-up popups now come to the front over the library and the queue.
- [x] `[lib] <action> "<item>" on zone <id>: <code>` says where a library action went; a refusal
      stays 10 s on screen.
- [ ] On a board: `docs/HARDWARE_TEST.md` "Menus, zones and the sleep", above all step 4 (the
      library after an ungroup), which the code alone could not settle.
- [x] *Play here* in the zone list: Roon's `transfer_zone` moves the queue, track and position to
      another zone, and the panel follows it there (a pin moves with it). tft-core-client v0.1.3
      (`Client::transferZone`); companion `POST /api/roon/transfer`; console `transfer <zone>`.
- [x] Proved on the Waveshare, direct mode, from the console: both ways, position kept, pin moved.
- [ ] On a board: `docs/HARDWARE_TEST.md` "Play here" steps 1 and 5 (the button on the glass, a
      refusal) and a companion panel.
- [x] Zone list rows read at a glance (name fixed, state as a symbol, track scrolling); the actions
      sit behind a *•••* that asks first (*Move it here*, *Play here too*, *Ungroup*, *Cancel*):
      a question per action, its green button the only one that acts; a group's row lists its
      speakers (`ZoneInfo::outputNames`), not the server's "Denon 150 R + 1".
- Flash with *Play here*: CrowPanel 1,853,152 B (+2,384), 178,464 B left in its slot; about
  +2.5 KB on each P4.
- Flash: CrowPanel 1,850,768 B, 180,848 B left in its slot; about +4.3 KB on each P4.

## French interface (2026-12-16, branch `ui-french`)

Every screen, the setup portal and the panel's page in English or French: Settings → *Language*
(the panel restarts), console `lang en|fr`. Taken from batch 4 of PR #2, which was set aside in
December, and redone on today's screens: one table of 450 strings (`src/app/i18n_strings.inc`),
French typography checked by a host test. Logs and the console stay English; names the music server
gives (*Play Now*, *Albums*) stay as it gives them. The CrowPanel builds without French
(`-DI18N_NO_FR`): its flash decides what the firmware can still grow, and the table folds away
there.
- [x] Host tests (`test/test_i18n`): both columns complete, same printf arguments, same line count,
      French spacing and apostrophes; the page templates filled at compile and run time.
- [x] Simulator: every screen in French at 1024 x 600, read through; days on the wake page and
      the timer's *Aucune* shortened or reworded to fit.
- [x] Flash against v0.1.42: CrowPanel **+1,296 B** (1,904,016 → 1,905,312 B, English only,
      126,304 B left in its slot); a first build was +5,312 B because a few calls picked their
      string at run time, which links the whole table. Waveshare +27,424 B (3,496,672 B), VIEWE
      +27,600 B (2,274,288 B): the French column, the run-time page fill and the language row.
- [ ] Waveshare and VIEWE on a real panel: the checklist in `docs/HARDWARE_TEST.md`.

## Feeds that have moved (2026-12-22)

Seen in Toulouse: the addresses newspapers print (Le Monde's `http://…/une.xml`) answer a redirect,
and Arduino's HTTPClient follows none that changes scheme, no 308 and no relative `Location`, so
the clock said `HTTP 301` and nothing else. `src/net/http_get.cpp` now follows them itself, 5 hops
at most, for every plain GET (news, weather, lyrics), with the rules in `src/net/http_redirect.h`.
A token never follows a redirect to another origin.
- [x] Host test `test/test_http_redirect` (8 cases: codes, schemes, paths, relative, origins).
- [x] CrowPanel: Le Monde over http, franceinfo's old domain, La Dépêche's old path: headlines all
      three; lyrics from TFT-LYRICS-API with a token unchanged.
- Not done, by choice (Vincent, 2026-12-22): taking the time zone from the weather town. The
  time zone stays the listener's setting.

## Other boards (not started)

- **Guition JC1060P470C** (ESP32-P4, JD9165, 16 MB flash) — asked by a user 2026-11-11; about half a day
  of code, but blocked until someone can test on the board. Details: `docs/HARDWARE.md#other-boards`.
- Install page: the board choice exists since 2026-11-15, so a new board is one more entry and one
  more manifest — no longer blocked on the chip being unique.

## To discuss (estimated 2026-11-07, not started)

- **More languages** — French is done (see above). Another Latin language (DE, ES, IT, PT, NL, PL,
  CS, SV…) is one more column of 450 strings and ~25 KB on a P4 board; Latin Extended-A already
  covers them. Greek / Cyrillic: +30–50 KB (two font weights), which would also make lyrics in those
  scripts readable (boxes today). CJK: too big for flash, needs the microSD.
- Smaller ideas: a quick small cover before the big one, a French user guide / site, release builds in CI.

## Phase 3 — polish

- Companion push channel (SSE/WebSocket) instead of polling
- Wider scripts (CJK…) from the microSD card (tiny_ttf)
- Double framebuffer + vsync if tearing shows; PCLK tuning
- Enclosure / stand
