// The sleep timer: pause the followed zone after so many minutes, at once or once the song
// playing at that moment ends, with the volume eased down over the last seconds so the stop is
// not a cut, and put back after the pause so the next morning starts at the usual level.
// Pure (no clock, no network): the net task feeds it the time and the zone's state, and it
// answers with what to do. Host-tested in test/test_sleep_timer.
#pragma once

#include <Arduino.h>

#include <cstdint>

namespace net::sleeptimer {

constexpr uint32_t FADE_MS = 30000;      // the default fade: the volume slides down over the last 30 s
constexpr uint32_t RESTORE_AFTER_MS = 2500;   // the pause has taken; then the levels go back

enum class Action : uint8_t {
    None,
    Fade,      // set every absolute volume to `level` of its original (1 = untouched, 0 = floor)
    Pause,     // pause the zone (the fade reached its end, or the song ended)
    Restore,   // put the original volumes back; the timer is over
};

struct Step {
    Action action = Action::None;
    float level = 1;   // for Fade
};

struct Timer {
    // What the user asked for; `endsAt` = 0 means no timer.
    uint32_t endsAt = 0;
    bool finishSong = false;
    uint32_t fadeMs = FADE_MS;   // how long the volume takes to slide down (30 s, 5 or 10 min)
    uint32_t fadeSpan = FADE_MS; // this run's fade: fadeMs, or less when less time is left

    // Progress.
    bool fading = false;      // the volumes are below their original levels
    bool paused = false;      // the pause was sent, the restore is due
    uint32_t pausedAt = 0;
    String songAtEnd;         // finishSong: the track playing when the time ran out
    bool waitingSongEnd = false;

    bool active() const { return endsAt != 0; }

    void start(uint32_t now, uint32_t minutes, bool finishTheSong, uint32_t fade = FADE_MS) {
        *this = Timer();
        endsAt = now + minutes * 60000u;
        if (!endsAt) endsAt = 1;   // 0 min: stops at the next tick, still "on" until then
        finishSong = finishTheSong;
        fadeMs = fade ? fade : FADE_MS;
        fadeSpan = spanFor(minutes * 60000u);
    }

    // Cancelled by the user: the volumes go back if a fade had begun, else nothing to do.
    Step cancel() {
        bool wasFading = fading;
        *this = Timer();
        return {wasFading ? Action::Restore : Action::None, 1};
    }

    // "+15 min" from the header: more time, from the planned end or from now if that end has
    // passed (waiting for the song, or already fading). A fade under way is undone (Restore).
    // Too late once the pause went out.
    Step extend(uint32_t now, uint32_t minutes) {
        if (!endsAt || paused) return {};
        bool restore = fading;
        uint32_t base = waitingSongEnd || (int32_t)(endsAt - now) <= 0 ? now : endsAt;
        endsAt = base + minutes * 60000u;
        if (!endsAt) endsAt = 1;
        waitingSongEnd = false;
        songAtEnd = "";
        fading = false;
        fadeSpan = spanFor(endsAt - now);
        return {restore ? Action::Restore : Action::None, 1};
    }

    // Minutes left before the pause is due (rounded up), 0 when it is waiting for the song's end.
    uint32_t remainingMs(uint32_t now) const {
        if (!endsAt || waitingSongEnd) return 0;
        int32_t d = (int32_t)(endsAt - now);
        return d > 0 ? (uint32_t)d : 0;
    }

    // One tick. `playing`: the zone plays; `track`: a key that changes with the song (empty =
    // none); `positionMs` / `durationMs`: where the song is (0 duration = unknown).
    Step tick(uint32_t now, bool playing, const String &track, int32_t positionMs, uint32_t durationMs) {
        if (!endsAt) return {};
        if (paused) {
            if ((int32_t)(now - pausedAt) < (int32_t)RESTORE_AFTER_MS) return {};
            bool restore = fading;
            *this = Timer();
            return {restore ? Action::Restore : Action::None, 1};
        }
        // Until the time is up: a fade in the last FADE_MS, only for a stop at once.
        int32_t left = (int32_t)(endsAt - now);
        if (left > 0 && !waitingSongEnd) {
            if (finishSong || left > (int32_t)fadeSpan || !playing) return {};
            fading = true;
            return {Action::Fade, (float)left / fadeSpan};
        }
        // Time is up.
        if (!playing) return finish(now, false);   // nothing to stop: over, levels back if touched
        if (!finishSong) return finish(now, true);
        if (!waitingSongEnd) {
            waitingSongEnd = true;
            songAtEnd = track;
            // The fade runs to the song's end: fadeMs, or what is left of the song if shorter.
            int32_t toEnd = durationMs ? (int32_t)durationMs - positionMs : 0;
            fadeSpan = spanFor(toEnd > 0 ? (uint32_t)toEnd : 0);
        }
        if (track != songAtEnd) return finish(now, true);   // the song ended: the next one began
        // A song with no end to wait for (a radio stream) is paused at once rather than all night.
        if (!durationMs) return finish(now, true);
        // The last seconds of that song: ease down toward its end.
        {
            int32_t toEnd = (int32_t)durationMs - positionMs;
            if (toEnd <= 0) return finish(now, true);
            if (toEnd <= (int32_t)fadeSpan) {
                fading = true;
                return {Action::Fade, (float)toEnd / fadeSpan};
            }
        }
        return {};
    }

private:
    // A fade never longer than the time there is (a 5 min fade on a 1 min timer starts at once,
    // from the full level, rather than at 20 %); never zero.
    uint32_t spanFor(uint32_t available) const {
        uint32_t span = available && available < fadeMs ? available : fadeMs;
        return span ? span : 1;
    }

    Step finish(uint32_t now, bool pause) {
        if (pause) {
            paused = true;
            pausedAt = now;
            return {Action::Pause, 0};
        }
        bool restore = fading;
        *this = Timer();
        return {restore ? Action::Restore : Action::None, 1};
    }
};

}  // namespace net::sleeptimer
