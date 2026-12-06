#include <net/sleep_timer.h>
#include <unity.h>

using namespace net::sleeptimer;

void setUp() {}
void tearDown() {}

const uint32_t MIN = 60000;

void test_nothing_happens_before_the_last_half_minute() {
    Timer t;
    t.start(1000, 15, false);
    TEST_ASSERT_TRUE(t.active());
    TEST_ASSERT_EQUAL(15 * MIN, t.remainingMs(1000));
    TEST_ASSERT_EQUAL((int)Action::None, (int)t.tick(1000 + 5 * MIN, true, "a", 0, 300000).action);
    TEST_ASSERT_EQUAL((int)Action::None, (int)t.tick(1000 + 15 * MIN - FADE_MS - 1, true, "a", 0, 300000).action);
}

void test_the_volume_eases_down_then_the_zone_pauses_and_the_levels_come_back() {
    Timer t;
    t.start(0, 1, false);
    Step s = t.tick(MIN - 20000, true, "a", 0, 300000);
    TEST_ASSERT_EQUAL((int)Action::Fade, (int)s.action);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 20000.0f / FADE_MS, s.level);
    s = t.tick(MIN - 3000, true, "a", 0, 300000);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.1f, s.level);
    s = t.tick(MIN, true, "a", 0, 300000);
    TEST_ASSERT_EQUAL((int)Action::Pause, (int)s.action);
    TEST_ASSERT_EQUAL((int)Action::None, (int)t.tick(MIN + 1000, false, "a", 0, 300000).action);
    s = t.tick(MIN + RESTORE_AFTER_MS, false, "a", 0, 300000);
    TEST_ASSERT_EQUAL((int)Action::Restore, (int)s.action);
    TEST_ASSERT_FALSE(t.active());
}

void test_a_zone_already_paused_ends_the_timer_without_a_pause() {
    Timer t;
    t.start(0, 1, false);
    TEST_ASSERT_EQUAL((int)Action::None, (int)t.tick(MIN - 10000, false, "a", 0, 300000).action);   // no fade
    TEST_ASSERT_EQUAL((int)Action::None, (int)t.tick(MIN + 1, false, "a", 0, 300000).action);
    TEST_ASSERT_FALSE(t.active());
}

void test_finishing_the_song_waits_for_the_next_one() {
    Timer t;
    t.start(0, 1, true);
    TEST_ASSERT_EQUAL((int)Action::None, (int)t.tick(MIN - 5000, true, "a", 100000, 300000).action);   // no early fade
    TEST_ASSERT_EQUAL((int)Action::None, (int)t.tick(MIN + 1, true, "a", 100000, 300000).action);
    TEST_ASSERT_EQUAL(0, t.remainingMs(MIN + 1));   // waiting on the song, not on the clock
    TEST_ASSERT_EQUAL((int)Action::None, (int)t.tick(MIN + 60000, true, "a", 200000, 300000).action);
    Step s = t.tick(MIN + 160000, true, "a", 280000, 300000);   // 20 s before its end
    TEST_ASSERT_EQUAL((int)Action::Fade, (int)s.action);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 20000.0f / FADE_MS, s.level);
    s = t.tick(MIN + 181000, true, "b", 0, 250000);   // the next song began
    TEST_ASSERT_EQUAL((int)Action::Pause, (int)s.action);
    s = t.tick(MIN + 181000 + RESTORE_AFTER_MS, false, "b", 0, 250000);
    TEST_ASSERT_EQUAL((int)Action::Restore, (int)s.action);
}

void test_finishing_the_song_pauses_at_its_very_end_too() {
    Timer t;
    t.start(0, 1, true);
    t.tick(MIN + 1, true, "a", 100000, 300000);
    Step s = t.tick(MIN + 2000, true, "a", 300000, 300000);   // position reached the duration
    TEST_ASSERT_EQUAL((int)Action::Pause, (int)s.action);
}

// A radio stream never changes track and has no duration: waiting for its end would wait all night.
void test_a_song_without_an_end_is_paused_at_once() {
    Timer t;
    t.start(0, 1, true);
    TEST_ASSERT_EQUAL((int)Action::None, (int)t.tick(MIN - 1, true, "radio", 5000, 0).action);
    TEST_ASSERT_EQUAL((int)Action::Pause, (int)t.tick(MIN + 1, true, "radio", 5000, 0).action);
}

void test_extending_adds_time_and_undoes_a_fade() {
    Timer t;
    t.start(0, 15, false);
    TEST_ASSERT_EQUAL((int)Action::None, (int)t.extend(MIN, 15).action);
    TEST_ASSERT_EQUAL(29 * MIN, t.remainingMs(MIN));                       // from the planned end
    t.tick(30 * MIN - 10000, true, "a", 0, 300000);                         // fading
    TEST_ASSERT_EQUAL((int)Action::Restore, (int)t.extend(30 * MIN - 10000, 15).action);
    TEST_ASSERT_EQUAL((int)Action::None, (int)t.tick(30 * MIN, true, "a", 0, 300000).action);   // no pause now
    TEST_ASSERT_EQUAL(15 * MIN, t.remainingMs(30 * MIN));                   // the end moved 15 min on
}

void test_extending_while_waiting_for_the_song_counts_from_now() {
    Timer t;
    t.start(0, 1, true);
    t.tick(MIN + 1, true, "a", 100000, 300000);                             // waiting on the song
    TEST_ASSERT_EQUAL((int)Action::None, (int)t.extend(2 * MIN, 15).action);
    TEST_ASSERT_EQUAL(15 * MIN, t.remainingMs(2 * MIN));
    TEST_ASSERT_EQUAL((int)Action::None, (int)t.tick(2 * MIN + 1000, true, "b", 0, 300000).action);   // a new song: no pause
}

void test_extending_after_the_pause_or_without_a_timer_does_nothing() {
    Timer t;
    TEST_ASSERT_EQUAL((int)Action::None, (int)t.extend(0, 15).action);
    TEST_ASSERT_FALSE(t.active());
    t.start(0, 1, false);
    TEST_ASSERT_EQUAL((int)Action::Pause, (int)t.tick(MIN, true, "a", 0, 300000).action);   // pause sent
    TEST_ASSERT_EQUAL((int)Action::None, (int)t.extend(MIN + 100, 15).action);               // too late
    t.tick(MIN + 100 + RESTORE_AFTER_MS, false, "a", 0, 300000);
    TEST_ASSERT_FALSE(t.active());                                                            // over, not extended
}

// A 10 min fade: it begins 10 min before the end, at the full level, and reaches the floor there.
void test_a_long_fade_starts_earlier() {
    Timer t;
    t.start(0, 30, false, 10 * MIN);
    TEST_ASSERT_EQUAL((int)Action::None, (int)t.tick(20 * MIN - 1000, true, "a", 0, 300000).action);
    Step s = t.tick(25 * MIN, true, "a", 0, 300000);
    TEST_ASSERT_EQUAL((int)Action::Fade, (int)s.action);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.5f, s.level);
    TEST_ASSERT_EQUAL((int)Action::Pause, (int)t.tick(30 * MIN, true, "a", 0, 300000).action);
    TEST_ASSERT_EQUAL((int)Action::Restore, (int)t.tick(30 * MIN + RESTORE_AFTER_MS, false, "a", 0, 300000).action);
}

// A fade longer than the timer starts at once, from the full level.
void test_a_fade_longer_than_the_timer_spans_the_whole_timer() {
    Timer t;
    t.start(0, 2, false, 10 * MIN);
    Step s = t.tick(1000, true, "a", 0, 300000);
    TEST_ASSERT_EQUAL((int)Action::Fade, (int)s.action);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 1.0f - 1000.0f / (2 * MIN), s.level);
}

// Letting the song finish with a long fade: the fade covers what is left of the song.
void test_a_long_fade_with_the_song_covers_its_rest() {
    Timer t;
    t.start(0, 1, true, 5 * MIN);
    t.tick(MIN, true, "a", 60000, 240000);                                 // 3 min of the song left
    Step s = t.tick(MIN + 90000, true, "a", 150000, 240000);               // half of it gone
    TEST_ASSERT_EQUAL((int)Action::Fade, (int)s.action);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.5f, s.level);
}

void test_cancelling_restores_only_if_the_fade_began() {
    Timer t;
    t.start(0, 1, false);
    TEST_ASSERT_EQUAL((int)Action::None, (int)t.cancel().action);
    TEST_ASSERT_FALSE(t.active());
    t.start(0, 1, false);
    t.tick(MIN - 1000, true, "a", 0, 300000);
    TEST_ASSERT_EQUAL((int)Action::Restore, (int)t.cancel().action);
    TEST_ASSERT_FALSE(t.active());
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_nothing_happens_before_the_last_half_minute);
    RUN_TEST(test_the_volume_eases_down_then_the_zone_pauses_and_the_levels_come_back);
    RUN_TEST(test_a_zone_already_paused_ends_the_timer_without_a_pause);
    RUN_TEST(test_finishing_the_song_waits_for_the_next_one);
    RUN_TEST(test_finishing_the_song_pauses_at_its_very_end_too);
    RUN_TEST(test_a_song_without_an_end_is_paused_at_once);
    RUN_TEST(test_extending_adds_time_and_undoes_a_fade);
    RUN_TEST(test_extending_while_waiting_for_the_song_counts_from_now);
    RUN_TEST(test_extending_after_the_pause_or_without_a_timer_does_nothing);
    RUN_TEST(test_a_long_fade_starts_earlier);
    RUN_TEST(test_a_fade_longer_than_the_timer_spans_the_whole_timer);
    RUN_TEST(test_a_long_fade_with_the_song_covers_its_rest);
    RUN_TEST(test_cancelling_restores_only_if_the_fade_began);
    return UNITY_END();
}
