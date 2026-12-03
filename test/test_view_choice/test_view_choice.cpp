// The view the panel shows. The case that broke (2026-12-03): the clock saved, a song with no
// lyrics, a swipe to the lyrics or the cover - and the panel went straight back to the clock.
#include <app/view_choice.h>
#include <unity.h>

using namespace ui::viewchoice;

void setUp() {}
void tearDown() {}

static void eq(View want, View got) { TEST_ASSERT_EQUAL_UINT8((uint8_t)want, (uint8_t)got); }

void test_no_track_shows_the_clock_only_if_chosen() {
    eq(View::Clock, wanted(false, false, 2, false, View::Lyrics));
    eq(View::Lyrics, wanted(false, false, 0, false, View::Lyrics));
    eq(View::Lyrics, wanted(false, false, 1, false, View::Lyrics));
}

void test_a_track_with_lyrics_shows_the_saved_view() {
    eq(View::Lyrics, wanted(true, false, 0, false, View::Cover));
    eq(View::Cover, wanted(true, false, 1, false, View::Lyrics));
    eq(View::Clock, wanted(true, false, 2, false, View::Lyrics));
}

void test_no_lyrics_turns_to_the_cover_unless_the_clock_was_chosen() {
    eq(View::Cover, wanted(true, true, 0, false, View::Lyrics));
    eq(View::Cover, wanted(true, true, 1, false, View::Lyrics));
    eq(View::Clock, wanted(true, true, 2, false, View::Lyrics));
}

void test_a_swipe_on_a_song_without_lyrics_holds_even_with_the_clock_saved() {
    eq(View::Lyrics, wanted(true, true, 2, true, View::Lyrics));
    eq(View::Cover, wanted(true, true, 2, true, View::Cover));
    eq(View::Lyrics, wanted(true, true, 0, true, View::Lyrics));
    eq(View::Clock, wanted(true, true, 0, true, View::Clock));
}

void test_a_swipe_on_an_earlier_song_does_not_hold() {
    eq(View::Clock, wanted(true, true, 2, false, View::Lyrics));
    eq(View::Cover, wanted(true, true, 0, false, View::Lyrics));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_no_track_shows_the_clock_only_if_chosen);
    RUN_TEST(test_a_track_with_lyrics_shows_the_saved_view);
    RUN_TEST(test_no_lyrics_turns_to_the_cover_unless_the_clock_was_chosen);
    RUN_TEST(test_a_swipe_on_a_song_without_lyrics_holds_even_with_the_clock_saved);
    RUN_TEST(test_a_swipe_on_an_earlier_song_does_not_hold);
    return UNITY_END();
}
