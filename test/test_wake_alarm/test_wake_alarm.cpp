#include <net/wake_alarm.h>
#include <unity.h>

#include <vector>

using namespace net::wake;

void setUp() {}
void tearDown() {}

tm at(int yday, int wday, int hour, int minute) {
    tm t{};
    t.tm_year = 2026 - 1900;
    t.tm_yday = yday;
    t.tm_wday = wday;
    t.tm_hour = hour;
    t.tm_min = minute;
    return t;
}

void test_it_rings_once_at_its_minute_on_its_days() {
    Alarm a;
    TEST_ASSERT_FALSE(a.due(at(100, 1, 7, 29), true, 7 * 60 + 30, WEEKDAYS));
    TEST_ASSERT_TRUE(a.due(at(100, 1, 7, 30), true, 7 * 60 + 30, WEEKDAYS));    // Monday 7:30
    TEST_ASSERT_FALSE(a.due(at(100, 1, 7, 30), true, 7 * 60 + 30, WEEKDAYS));   // once
    TEST_ASSERT_FALSE(a.due(at(100, 1, 7, 31), true, 7 * 60 + 30, WEEKDAYS));
    TEST_ASSERT_TRUE(a.due(at(101, 2, 7, 30), true, 7 * 60 + 30, WEEKDAYS));    // Tuesday again
}

// Rung at 7:20, then set for 7:27 the same morning: 7:27 rings too.
void test_a_time_changed_after_the_ring_rings_the_same_day() {
    Alarm a;
    TEST_ASSERT_TRUE(a.due(at(100, 1, 7, 20), true, 7 * 60 + 20, ONCE));
    TEST_ASSERT_FALSE(a.due(at(100, 1, 7, 21), true, 7 * 60 + 20, ONCE));
    TEST_ASSERT_TRUE(a.due(at(100, 1, 7, 27), true, 7 * 60 + 27, ONCE));
    TEST_ASSERT_FALSE(a.due(at(100, 1, 7, 28), true, 7 * 60 + 27, ONCE));
}

void test_not_on_other_days_off_or_without_a_clock() {
    Alarm a;
    TEST_ASSERT_FALSE(a.due(at(105, 6, 7, 30), true, 7 * 60 + 30, WEEKDAYS));   // Saturday
    TEST_ASSERT_TRUE(a.due(at(105, 6, 7, 30), true, 7 * 60 + 30, WEEKENDS));
    Alarm b;
    TEST_ASSERT_FALSE(b.due(at(100, 1, 7, 30), false, 7 * 60 + 30, EVERY_DAY));
    tm noClock = at(0, 4, 7, 30);
    noClock.tm_year = 70;   // 1970: SNTP has not answered
    TEST_ASSERT_FALSE(b.due(noClock, true, 7 * 60 + 30, EVERY_DAY));
}

// A panel busy at the minute (Wi-Fi coming back) still rings a little late, not an hour late.
void test_a_few_minutes_late_still_rings_not_later() {
    Alarm a;
    TEST_ASSERT_TRUE(a.due(at(100, 1, 7, 34), true, 7 * 60 + 30, EVERY_DAY));
    Alarm b;
    TEST_ASSERT_FALSE(b.due(at(100, 1, 7, 35), true, 7 * 60 + 30, EVERY_DAY));
}

void test_the_volume_rises_from_silence_to_the_wake_level() {
    TEST_ASSERT_EQUAL_FLOAT(0.0f, rampLevel(0));
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.5f, rampLevel(RAMP_MS / 2));
    TEST_ASSERT_EQUAL_FLOAT(1.0f, rampLevel(RAMP_MS));
    TEST_ASSERT_EQUAL_FLOAT(1.0f, rampLevel(RAMP_MS * 3));
}

void test_the_days_read_as_words() {
    TEST_ASSERT_EQUAL_STRING("every day", daysText(EVERY_DAY));
    TEST_ASSERT_EQUAL_STRING("weekdays", daysText(WEEKDAYS));
    TEST_ASSERT_EQUAL_STRING("once", daysText(ONCE));
    TEST_ASSERT_EQUAL_STRING("weekends", daysText(WEEKENDS));
}

struct Z {
    String id, name;
};

void test_the_zone_is_found_by_id_then_by_name_after_a_regroup() {
    std::vector<Z> zones = {{"z1", "Kitchen"}, {"z9", "Bedroom + 1"}, {"z3", "Office"}};
    TEST_ASSERT_EQUAL(2, findZone(zones, "z3", "Office"));
    TEST_ASSERT_EQUAL(1, findZone(zones, "z2", "Bedroom"));          // grouped since: a new id, "+ 1"
    TEST_ASSERT_EQUAL(0, findZone(zones, "z0", "Kitchen + 1"));      // split since
    TEST_ASSERT_EQUAL(-1, findZone(zones, "z5", "Garden"));
    TEST_ASSERT_EQUAL(-1, findZone(zones, "z5", ""));
}

void test_the_time_to_the_next_ring_and_the_sunrise_before_it() {
    tm t = at(100, 1, 7, 20);   // Monday 7:20:00
    TEST_ASSERT_EQUAL(10 * 60000, msToRing(t, true, 7 * 60 + 30, WEEKDAYS));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.0f, sunrise(msToRing(t, true, 7 * 60 + 30, WEEKDAYS)));
    t.tm_min = 25;
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.5f, sunrise(msToRing(t, true, 7 * 60 + 30, WEEKDAYS)));
    t.tm_min = 10;
    TEST_ASSERT_TRUE(sunrise(msToRing(t, true, 7 * 60 + 30, WEEKDAYS)) < 0);   // too early
    tm fri = at(104, 5, 23, 0);   // Friday 23:00: the next weekday ring is Monday, not within a day
    TEST_ASSERT_EQUAL(-1, msToRing(fri, true, 7 * 60 + 30, WEEKDAYS));
    tm sun = at(106, 0, 23, 0);   // Sunday 23:00: Monday 7:30 is 8 h 30 away
    TEST_ASSERT_EQUAL((8 * 60 + 30) * 60000, msToRing(sun, true, 7 * 60 + 30, WEEKDAYS));
    TEST_ASSERT_EQUAL(-1, msToRing(sun, false, 7 * 60 + 30, WEEKDAYS));
}

// Once: rings at the next minute whatever the day, and the page can say when.
void test_once_rings_on_any_day() {
    Alarm a;
    TEST_ASSERT_TRUE(a.due(at(105, 6, 7, 30), true, 7 * 60 + 30, ONCE));   // a Saturday too
    tm sat = at(105, 6, 23, 0);
    TEST_ASSERT_EQUAL((8 * 60 + 30) * 60000, msToRing(sat, true, 7 * 60 + 30, ONCE));
}

void test_days_to_the_next_ring() {
    tm mon = at(100, 1, 6, 0);   // Monday 6:00
    TEST_ASSERT_EQUAL(0, daysToRing(mon, true, 7 * 60 + 30, WEEKDAYS, false));    // today
    TEST_ASSERT_EQUAL(1, daysToRing(mon, true, 7 * 60 + 30, WEEKDAYS, true));     // skipped: Tuesday
    TEST_ASSERT_EQUAL(1, daysToRing(mon, true, 5 * 60, WEEKDAYS, false));         // gone today: tomorrow
    tm fri = at(104, 5, 23, 0);   // Friday night: weekdays next ring Monday, in 3 days
    TEST_ASSERT_EQUAL(3, daysToRing(fri, true, 7 * 60 + 30, WEEKDAYS, false));
    TEST_ASSERT_EQUAL(4, daysToRing(fri, true, 7 * 60 + 30, WEEKDAYS, true));
    TEST_ASSERT_EQUAL(1, daysToRing(fri, true, 7 * 60 + 30, ONCE, false));
    TEST_ASSERT_EQUAL(-1, daysToRing(fri, true, 7 * 60 + 30, ONCE, true));        // skipped once: never
    TEST_ASSERT_EQUAL(-1, daysToRing(fri, false, 7 * 60 + 30, EVERY_DAY, false));
    TEST_ASSERT_EQUAL(-1, daysToRing(fri, true, 7 * 60 + 30, 0, false));          // no day
    TEST_ASSERT_EQUAL(14, daysToRing(at(100, 1, 8, 0), true, 7 * 60 + 30, 0x02, true));   // Mondays, skipped
}

void test_once_is_saved_as_once() {
    TEST_ASSERT_EQUAL_UINT8(ONCE, savedDays(ONCE));
    TEST_ASSERT_EQUAL_UINT8(EVERY_DAY, savedDays(0));
    TEST_ASSERT_EQUAL_UINT8(WEEKDAYS, savedDays(WEEKDAYS));
    TEST_ASSERT_EQUAL_UINT8(WEEKENDS, savedDays(WEEKENDS));
}

void test_the_wake_levels_are_kept_and_replaced() {
    String blob = withLevel("", "out-a", 42);
    blob = withLevel(blob, "out-b", -23.5f);
    TEST_ASSERT_EQUAL_STRING("out-a\t42.00\nout-b\t-23.50\n", blob.c_str());
    blob = withLevel(blob, "out-a", 30);   // a hand on the volume: replaced, not added
    std::vector<Level> l = parseLevels(blob);
    TEST_ASSERT_EQUAL(2, (int)l.size());
    TEST_ASSERT_EQUAL_FLOAT(30.0f, l[0].value);
    TEST_ASSERT_EQUAL_FLOAT(-23.5f, l[1].value);
    TEST_ASSERT_EQUAL(0, (int)parseLevels("").size());
    TEST_ASSERT_EQUAL(0, (int)parseLevels("broken").size());
}

void test_the_rise_climbs_to_the_wake_level_not_the_volume_left() {
    std::vector<Level> saved = parseLevels("out-a\t30.00\n");
    TEST_ASSERT_EQUAL_FLOAT(30.0f, targetLevel(saved, "out-a", 80));   // turned up last night
    TEST_ASSERT_EQUAL_FLOAT(55.0f, targetLevel(saved, "out-b", 55));   // first wake-up: the volume it has
}

void test_the_page_shows_the_zone_wake_level() {
    std::vector<Level> saved = parseLevels("a\t4.00\nb\t-23.50\nc\t30.00\n");
    TEST_ASSERT_EQUAL_STRING("4", levelText(saved, std::vector<String>{"a"}).c_str());
    TEST_ASSERT_EQUAL_STRING("-23.5 +1", levelText(saved, std::vector<String>{"b", "c"}).c_str());
    TEST_ASSERT_EQUAL_STRING("", levelText(saved, std::vector<String>{"z"}).c_str());
}

void test_the_radio_backs_up_a_silent_wake_up() {
    using net::wake::Failure;
    using net::wake::backupDue;
    // Every failure before music, with a radio saved: the radio.
    TEST_ASSERT_TRUE(backupDue(Failure::ZoneNotFound, true, false));
    TEST_ASSERT_TRUE(backupDue(Failure::NoZone, true, false));
    TEST_ASSERT_TRUE(backupDue(Failure::NoAnswer, true, false));
    TEST_ASSERT_TRUE(backupDue(Failure::NeverPlayed, true, false));
    // Played, then stopped: a person did it, the radio does not start behind their back.
    TEST_ASSERT_FALSE(backupDue(Failure::Stopped, true, false));
    // No radio saved, or the radio itself failed: nothing more.
    TEST_ASSERT_FALSE(backupDue(Failure::NeverPlayed, false, false));
    TEST_ASSERT_FALSE(backupDue(Failure::NeverPlayed, true, true));
    TEST_ASSERT_FALSE(backupDue(Failure::ZoneNotFound, true, true));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_it_rings_once_at_its_minute_on_its_days);
    RUN_TEST(test_a_time_changed_after_the_ring_rings_the_same_day);
    RUN_TEST(test_not_on_other_days_off_or_without_a_clock);
    RUN_TEST(test_a_few_minutes_late_still_rings_not_later);
    RUN_TEST(test_the_volume_rises_from_silence_to_the_wake_level);
    RUN_TEST(test_the_wake_levels_are_kept_and_replaced);
    RUN_TEST(test_the_page_shows_the_zone_wake_level);
    RUN_TEST(test_the_rise_climbs_to_the_wake_level_not_the_volume_left);
    RUN_TEST(test_the_days_read_as_words);
    RUN_TEST(test_the_zone_is_found_by_id_then_by_name_after_a_regroup);
    RUN_TEST(test_the_time_to_the_next_ring_and_the_sunrise_before_it);
    RUN_TEST(test_once_rings_on_any_day);
    RUN_TEST(test_days_to_the_next_ring);
    RUN_TEST(test_once_is_saved_as_once);
    RUN_TEST(test_the_radio_backs_up_a_silent_wake_up);
    return UNITY_END();
}
