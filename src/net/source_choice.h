// Which source a panel uses when nobody chose one: it looks for both and takes what it finds.
//
// Pure and header-only, so the host tests (test/test_source_choice) call it as net.cpp does.
#pragma once

#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace settings {

// Where the panel gets what it shows. The companion reads the lyrics in the listener's own
// files; Direct talks to the music server itself. Heos follows a HEOS player (Denon, Marantz):
// whatever the hi-fi plays, from any service. Auto looks for all of them at every start and,
// while a hi-fi plays and the music server does not, follows the hi-fi.
// Stored in NVS as this number.
enum class SourceKind : uint8_t { Companion = 0, Direct = 1, Auto = 2, Heos = 3 };

}  // namespace settings

namespace sourcechoice {

using settings::SourceKind;

// The words used for it on the console, the setup portal and the web page.
inline const char *name(SourceKind k) {
    return k == SourceKind::Direct ? "direct" : k == SourceKind::Auto ? "auto" : k == SourceKind::Heos ? "heos" : "companion";
}
inline SourceKind parse(const char *word) {
    if (!strcmp(word, "direct") || !strcmp(word, "roon")) return SourceKind::Direct;
    if (!strcmp(word, "auto")) return SourceKind::Auto;
    if (!strcmp(word, "heos") || !strcmp(word, "hifi")) return SourceKind::Heos;
    return SourceKind::Companion;
}

// The setting as read from NVS. With none stored, this firmware is starting for the first time:
// a panel that already has Wi-Fi was running on its companion, so it keeps it (and the caller
// writes it down), because an update must never move a working panel to a source that waits for
// an approval. Only a new panel looks by itself.
inline SourceKind fromStored(bool present, uint8_t value, bool wifiStored) {
    if (!present) return wifiStored ? SourceKind::Companion : SourceKind::Auto;
    if (value == (uint8_t)SourceKind::Direct) return SourceKind::Direct;
    if (value == (uint8_t)SourceKind::Auto) return SourceKind::Auto;
    if (value == (uint8_t)SourceKind::Heos) return SourceKind::Heos;
    return SourceKind::Companion;
}

// A panel paired with its server before waits this long, once a companion answers, for the server
// to take its stored pairing back: otherwise every start would play a few seconds through the
// companion and then switch. The server's discovery repeats every 10 s, so this covers a second try.
constexpr uint32_t PAIRED_WAIT_MS = 12000;
// The source in use stopped answering and the other one is there: this long before switching.
constexpr uint32_t FALLBACK_MS = 15000;
// After falling back to the companion, the server is not taken again for this long, so a server
// that comes and goes cannot make the panel switch back and forth.
constexpr uint32_t HOLD_MS = 60000;
// The hi-fi plays and the music server does not: this long before following the hi-fi, so a
// pause on the server, which the player may report a moment later, does not move the panel.
constexpr uint32_t HEOS_TAKE_MS = 5000;
// The hi-fi stopped playing and the music server has not started: this long before going back
// to the server, so a Spotify pause between two songs keeps the panel where it is.
constexpr uint32_t HEOS_RELEASE_MS = 60000;

// What answers right now. `approved`: the server accepted this panel and sends its zones;
// `waiting`: the server answered and waits for someone to enable the panel in its settings;
// `playing`: a zone of the music source in use (companion or server) plays; `heos`: a HEOS
// player answers; `heosPlaying`: one of them plays.
struct Seen {
    bool companion = false;
    bool server = false;
    bool approved = false;
    bool waiting = false;
    bool playing = false;
    bool heos = false;
    bool heosPlaying = false;
};

enum class Active : uint8_t { Looking, Companion, Direct, Heos };

// Which source plays, step by step as things answer or stop answering. A choice made by hand is
// fixed. Auto plays through a companion as soon as one answers, keeps the server's pairing going
// behind it, and moves to the server once it accepts the panel: waiting for that approval never
// keeps the music off. Over that, the hi-fi: when a HEOS player plays and the music source does
// not, the panel follows the player (that is what the server cannot see: Spotify Connect,
// AirPlay, an input), and comes back as soon as the server plays again, or a minute after the
// hi-fi stopped. A hi-fi alone on the network, with no server or companion, is followed as it is.
// A zone picked by hand on the other side wins over all of that (pick()): see there.
class Chooser {
  public:
    Chooser(SourceKind setting, bool pairedBefore) : setting_(setting), pairedBefore_(pairedBefore) {
        if (setting == SourceKind::Companion) active_ = Active::Companion;
        if (setting == SourceKind::Direct) active_ = Active::Direct;
        if (setting == SourceKind::Heos) active_ = Active::Heos;
    }

    Active step(const Seen &seen, uint32_t nowMs) {
        seen_ = seen;
        if (setting_ != SourceKind::Auto) return active_;
        stepMusic(seen, nowMs);
        stepHifi(seen, nowMs);
        return active_ = onHeos_ ? Active::Heos : music_;
    }

    // Someone picked a zone of the other side in the zone list. The hi-fi picked: it is followed
    // until the music server *starts* playing (one already playing does not count, or the pick
    // would bounce straight back), or the player goes away. The server picked: the hi-fi is left
    // alone until it *starts* playing again, so a Spotify stream still going does not take the
    // panel back 5 s later. false = nothing to pick (no player answers, or auto is not on).
    bool pick(bool hifi) {
        if (setting_ != SourceKind::Auto) return false;
        if (hifi) {
            if (!seen_.heos) return false;
            onHeos_ = true;
            heosHeld_ = true;
            heosLeft_ = false;
        } else {
            if (music_ == Active::Looking) return false;
            onHeos_ = false;
            heosHeld_ = false;
            heosLeft_ = true;
        }
        wanting_ = heosQuiet_ = false;
        active_ = onHeos_ ? Active::Heos : music_;
        return true;
    }

    Active active() const { return active_; }
    // The source the music server side is at, under the hi-fi when the hi-fi is followed.
    Active music() const { return setting_ == SourceKind::Auto ? music_ : active_; }
    // Auto, playing through the companion, and the server waits for the panel to be enabled.
    bool awaitingApproval() const {
        return setting_ == SourceKind::Auto && active_ == Active::Companion && seen_.waiting;
    }

  private:
    // The companion and the server, as before the hi-fi existed.
    void stepMusic(const Seen &seen, uint32_t nowMs) {
        if (seen.companion && !companionSeen_) {
            companionSeen_ = true;
            companionSince_ = nowMs;
        }
        if (seen.server && !serverSeen_) {
            serverSeen_ = true;
            serverSince_ = nowMs;
        }
        switch (music_) {
            case Active::Looking:
                if (seen.approved) take(Active::Direct);
                else if (seen.companion && (!pairedBefore_ || nowMs - companionSince_ >= PAIRED_WAIT_MS))
                    take(Active::Companion);
                else if (seen.server && !seen.companion && (!pairedBefore_ || nowMs - serverSince_ >= PAIRED_WAIT_MS))
                    take(Active::Direct);
                break;
            case Active::Direct:
                if (seen.approved || !seen.companion) {
                    losing_ = false;
                    approvedHere_ = approvedHere_ || seen.approved;
                } else if (!approvedHere_ && !pairedBefore_) {
                    take(Active::Companion);   // still waiting for an approval: music first
                } else if (lost(nowMs)) {
                    take(Active::Companion);
                    held_ = true;
                    heldSince_ = nowMs;
                }
                break;
            case Active::Companion:
                if (seen.approved && (!held_ || nowMs - heldSince_ >= HOLD_MS)) {
                    take(Active::Direct);
                } else if (!seen.companion && seen.server) {
                    if (lost(nowMs)) take(Active::Direct);
                } else {
                    losing_ = false;
                }
                break;
            case Active::Heos:
                break;   // never the music side
        }
    }

    // The hi-fi over them. `playing` is the music source's word; the player's state is read
    // only once a player answers.
    void stepHifi(const Seen &seen, uint32_t nowMs) {
        bool nothingElse = music_ == Active::Looking && !seen.companion && !seen.server;
        bool serverStarted = seen.playing && !wasPlaying_, heosStarted = seen.heosPlaying && !wasHeosPlaying_;
        wasPlaying_ = seen.playing;
        wasHeosPlaying_ = seen.heosPlaying;
        if (seen.heos && !heosSeen_) {
            heosSeen_ = true;
            heosSince_ = nowMs;
        }
        if (!seen.heos) heosSeen_ = false;
        if (heosHeld_ && (serverStarted || !seen.heos)) heosHeld_ = false;
        if (heosLeft_ && (heosStarted || !seen.heos)) heosLeft_ = false;
        if (onHeos_ && heosHeld_) return;   // picked by hand: stays until the server starts
        if (!onHeos_ && heosLeft_) {        // left by hand: until the hi-fi starts again
            wanting_ = false;
            return;
        }
        if (onHeos_) {
            bool back = false;
            if (!seen.heos) back = music_ != Active::Looking;          // the player is gone
            else if (seen.playing && music_ != Active::Looking) back = true;   // the server plays: it wins
            else if (!seen.heosPlaying && music_ != Active::Looking) {
                if (!heosQuiet_) {
                    heosQuiet_ = true;
                    heosQuietSince_ = nowMs;
                }
                back = nowMs - heosQuietSince_ >= HEOS_RELEASE_MS;
            } else {
                heosQuiet_ = false;
            }
            if (back) {
                onHeos_ = false;
                heosQuiet_ = false;
                wanting_ = false;
            }
            return;
        }
        if (!seen.heos) {
            wanting_ = false;
            return;
        }
        if (seen.heosPlaying && !seen.playing) {
            if (!wanting_) {
                wanting_ = true;
                wantingSince_ = nowMs;
            }
            if (nowMs - wantingSince_ >= HEOS_TAKE_MS || nothingElse) follow();
        } else if (nothingElse && nowMs - heosSince_ >= PAIRED_WAIT_MS) {
            follow();   // the only thing on this network: follow it, playing or not
        } else {
            wanting_ = false;
        }
    }
    void follow() {
        onHeos_ = true;
        wanting_ = false;
        heosQuiet_ = false;
    }
    void take(Active a) {
        music_ = a;
        losing_ = false;
        approvedHere_ = a == Active::Direct && seen_.approved;
    }
    bool lost(uint32_t nowMs) {
        if (!losing_) {
            losing_ = true;
            lostSince_ = nowMs;
        }
        return nowMs - lostSince_ >= FALLBACK_MS;
    }

    SourceKind setting_;
    bool pairedBefore_;
    Active active_ = Active::Looking;   // what plays: the hi-fi when followed, else music_
    Active music_ = Active::Looking;    // the companion/server side, which goes on underneath
    Seen seen_;
    bool companionSeen_ = false, serverSeen_ = false, losing_ = false, held_ = false, approvedHere_ = false;
    uint32_t companionSince_ = 0, serverSince_ = 0, lostSince_ = 0, heldSince_ = 0;
    bool onHeos_ = false, heosSeen_ = false, wanting_ = false, heosQuiet_ = false;
    bool heosHeld_ = false, heosLeft_ = false;   // a pick by hand (pick())
    bool wasPlaying_ = false, wasHeosPlaying_ = false;
    uint32_t heosSince_ = 0, wantingSince_ = 0, heosQuietSince_ = 0;
};

// The line that says what the automatic choice found, for someone who has never heard of either.
// `companionLyrics`: the lyrics setting is left to find a companion, and one was found that way.
inline void describe(const Chooser &c, const Seen &seen, bool companionLyrics, const char *panelName, char *out,
                     size_t size) {
    switch (c.active()) {
        case Active::Looking:
            if (seen.companion)
                snprintf(out, size, "Found a TextFromTrack companion. Checking for a music server too...");
            else
                snprintf(out, size, "Looking for your music server, or a TextFromTrack companion, on this Wi-Fi...");
            break;
        case Active::Companion:
            if (c.awaitingApproval())
                snprintf(out, size, "Playing through the TextFromTrack companion. To play straight from your "
                                    "music server, enable \"%s\" in its Settings > Extensions.", panelName);
            else
                snprintf(out, size, "Found a TextFromTrack companion: music and lyrics come from it.");
            break;
        case Active::Direct:
            if (seen.waiting && !seen.approved)   // the server found, the panel not yet enabled in it
                snprintf(out, size, "Found your music server. One step left: in its Settings > Extensions, "
                                    "enable \"%s\".", panelName);
            else if (companionLyrics)
                snprintf(out, size, "Found your music server and a TextFromTrack companion: music from the "
                                    "server, lyrics from the companion.");
            else
                snprintf(out, size, "Found your music server: music comes from it directly.");
            break;
        case Active::Heos:
            if (seen.companion || seen.server)
                snprintf(out, size, "Following another source on the hi-fi (Spotify, AirPlay...) while your "
                                    "music server is quiet. Back to the server when it plays again.");
            else
                snprintf(out, size, "Found a HEOS player (Denon, Marantz): following what the hi-fi plays.");
            break;
    }
}

}  // namespace sourcechoice
