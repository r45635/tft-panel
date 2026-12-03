// Which of the three views the panel shows, from what it knows: pure, so the host tests can hold it.
//
// No track: the clock if it was chosen, else the lyrics view (it carries the status message).
// A track without lyrics: a view swiped to on this very track holds until the track changes,
// whatever was saved - before 2026-12-03 a saved clock overrode it, so a swipe away from the clock
// on a song with no lyrics snapped straight back. Otherwise the cover, unless the clock was chosen.
// A track with lyrics: the saved view.
#pragma once

#include <cstdint>

namespace ui::viewchoice {

enum class View : uint8_t { Lyrics, Cover, Clock };

inline View fromSaved(uint8_t saved) { return saved >= 2 ? View::Clock : saved == 1 ? View::Cover : View::Lyrics; }

inline View wanted(bool hasTrack, bool noLyrics, uint8_t saved, bool swipedOnThisTrack, View swipedTo) {
    if (!hasTrack) return saved >= 2 ? View::Clock : View::Lyrics;
    if (noLyrics && swipedOnThisTrack) return swipedTo;
    if (noLyrics && saved < 2) return View::Cover;
    return fromSaved(saved);
}

}  // namespace ui::viewchoice
