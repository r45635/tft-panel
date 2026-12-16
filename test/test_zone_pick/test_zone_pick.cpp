#include <net/zone_pick.h>
#include <unity.h>

using net::pick::choose;
using net::pick::Choice;
using net::pick::Memory;
using net::pick::MOVE_GRACE_MS;
using net::pick::PAUSED_HOLD_MS;
using net::pick::SUCCESSOR_GRACE_MS;

struct Z {
    String id, state, title;
    std::vector<String> outputIds;
};
using Zones = std::vector<Z>;

const std::vector<String> &outs(const Z &z) { return z.outputIds; }

void setUp() {}
void tearDown() {}

Choice pickOf(const Zones &zones, const String &pinned, const String &current, Memory &mem, uint32_t now) {
    return choose(zones, pinned, current, mem, now, outs);
}

// Follows the zone it is given, as the net task does after each list.
String follow(const Zones &zones, const String &pinned, String &current, Memory &mem, uint32_t now) {
    Choice c = pickOf(zones, pinned, current, mem, now);
    current = zones[c.index].id;
    return current;
}

void test_an_empty_list_follows_nothing() {
    Memory mem;
    TEST_ASSERT_EQUAL(-1, pickOf({}, "", "", mem, 1000).index);
}

void test_the_pinned_zone_wins() {
    Zones zones = {{"living", "playing", "A", {"out-living"}}, {"study", "stopped", "", {"out-study"}}};
    Memory mem;
    Choice c = pickOf(zones, "study", "living", mem, 1000);
    TEST_ASSERT_EQUAL(1, c.index);
    TEST_ASSERT_TRUE(c.pinned);
    TEST_ASSERT_EQUAL_STRING("", c.newPin.c_str());
}

void test_auto_follows_the_first_playing_zone() {
    Zones zones = {{"study", "stopped", "", {"out-study"}}, {"living", "playing", "A", {"out-living"}}};
    Memory mem;
    String current;
    TEST_ASSERT_EQUAL_STRING("living", follow(zones, "", current, mem, 1000).c_str());
}

// Pausing to regroup or to pick an album must not send the panel to the room that plays.
void test_a_paused_zone_is_kept_a_while_then_left_for_one_that_plays() {
    Zones zones = {{"kitchen", "playing", "K", {"out-kitchen"}}, {"living", "playing", "A", {"out-living"}}};
    Memory mem;
    String current = "living";
    TEST_ASSERT_EQUAL_STRING("living", follow(zones, "", current, mem, 1000).c_str());
    zones[1].state = "paused";
    TEST_ASSERT_EQUAL_STRING("living", follow(zones, "", current, mem, 2000).c_str());
    TEST_ASSERT_EQUAL_STRING("living", follow(zones, "", current, mem, 2000 + PAUSED_HOLD_MS - 1).c_str());
    TEST_ASSERT_EQUAL_STRING("kitchen", follow(zones, "", current, mem, 2000 + PAUSED_HOLD_MS).c_str());
}

void test_playing_again_restarts_the_pause_hold() {
    Zones zones = {{"kitchen", "playing", "K", {"out-kitchen"}}, {"living", "paused", "A", {"out-living"}}};
    Memory mem;
    String current = "living";
    follow(zones, "", current, mem, 1000);
    zones[1].state = "playing";
    follow(zones, "", current, mem, 1000 + PAUSED_HOLD_MS / 2);
    zones[1].state = "paused";
    follow(zones, "", current, mem, 1000 + PAUSED_HOLD_MS);
    TEST_ASSERT_EQUAL_STRING("living", follow(zones, "", current, mem, 1000 + PAUSED_HOLD_MS + 1000).c_str());
}

void test_a_stopped_zone_is_left_for_one_that_plays() {
    Zones zones = {{"kitchen", "playing", "K", {"out-kitchen"}}, {"living", "stopped", "", {"out-living"}}};
    Memory mem;
    String current = "living";
    TEST_ASSERT_EQUAL_STRING("kitchen", follow(zones, "", current, mem, 1000).c_str());
}

// Joining: the followed zone's id is gone, its outputs are in the group.
void test_a_grouped_zone_is_followed_into_its_group_and_the_pin_moves() {
    Zones before = {{"living", "playing", "A", {"out-living"}}, {"kitchen", "stopped", "", {"out-kitchen"}}};
    Memory mem;
    String current;
    follow(before, "living", current, mem, 1000);
    Zones after = {{"group1", "playing", "A", {"out-living", "out-kitchen"}}};
    Choice c = pickOf(after, "living", current, mem, 2000);
    TEST_ASSERT_EQUAL(0, c.index);
    TEST_ASSERT_TRUE(c.pinned);
    TEST_ASSERT_EQUAL_STRING("group1", c.newPin.c_str());
}

// Roon may send the removal of the old zones before the new one: the panel follows something else
// meanwhile, and must still land on the successor, pin included, when it arrives.
void test_the_successor_arriving_in_a_later_message_is_still_found() {
    Zones before = {{"study", "playing", "S", {"out-study"}}, {"group1", "paused", "A", {"out-living", "out-kitchen"}}};
    Memory mem;
    String current;
    follow(before, "group1", current, mem, 1000);
    Zones removed = {{"study", "playing", "S", {"out-study"}}};
    Choice c = pickOf(removed, "group1", current, mem, 2000);
    TEST_ASSERT_EQUAL_STRING("study", removed[c.index].id.c_str());
    TEST_ASSERT_FALSE(c.pinned);
    current = "study";
    Zones added = {{"study", "playing", "S", {"out-study"}},
                   {"living2", "paused", "A", {"out-living"}},
                   {"kitchen2", "stopped", "", {"out-kitchen"}}};
    c = pickOf(added, "group1", current, mem, 3000);
    TEST_ASSERT_EQUAL_STRING("living2", added[c.index].id.c_str());   // the first output's zone
    TEST_ASSERT_TRUE(c.pinned);
    TEST_ASSERT_EQUAL_STRING("living2", c.newPin.c_str());
}

void test_after_the_grace_the_lost_zone_is_forgotten() {
    Zones before = {{"study", "playing", "S", {"out-study"}}, {"living", "paused", "A", {"out-living"}}};
    Memory mem;
    String current;
    follow(before, "living", current, mem, 1000);
    Zones removed = {{"study", "playing", "S", {"out-study"}}};
    follow(removed, "living", current, mem, 2000);
    follow(removed, "living", current, mem, 2000 + SUCCESSOR_GRACE_MS);
    Zones back = {{"study", "playing", "S", {"out-study"}}, {"living9", "paused", "A", {"out-living"}}};
    Choice c = pickOf(back, "living", current, mem, 3000 + SUCCESSOR_GRACE_MS);
    TEST_ASSERT_EQUAL_STRING("study", back[c.index].id.c_str());
    TEST_ASSERT_FALSE(c.pinned);
    TEST_ASSERT_EQUAL_STRING("", c.newPin.c_str());
}

// Auto mode: the followed zone is regrouped; the pin (none) does not move, the panel follows.
void test_auto_follows_a_split_into_the_first_outputs_zone() {
    Zones before = {{"group1", "playing", "A", {"out-living", "out-kitchen"}}, {"study", "playing", "S", {"out-study"}}};
    Memory mem;
    String current;
    follow(before, "", current, mem, 1000);
    TEST_ASSERT_EQUAL_STRING("group1", current.c_str());
    Zones split = {{"study", "playing", "S", {"out-study"}},
                   {"kitchen", "stopped", "", {"out-kitchen"}},
                   {"living", "stopped", "", {"out-living"}}};
    Choice c = pickOf(split, "", current, mem, 2000);
    TEST_ASSERT_EQUAL_STRING("living", split[c.index].id.c_str());
    TEST_ASSERT_FALSE(c.pinned);
    TEST_ASSERT_EQUAL_STRING("", c.newPin.c_str());
}

// "Play here": the living room's music goes to the kitchen. The kitchen is stopped for a moment
// and the study plays; the panel goes to the kitchen anyway, and stays once it plays.
void test_the_music_moved_elsewhere_is_followed_there() {
    Memory mem;
    String current = "living";
    Zones before = {{"living", "playing", "A", {"out-living"}},
                    {"study", "playing", "B", {"out-study"}},
                    {"kitchen", "stopped", "", {"out-kitchen"}}};
    TEST_ASSERT_EQUAL_STRING("living", follow(before, "", current, mem, 1000).c_str());
    net::pick::moved(mem, "kitchen", 2000);
    Zones moving = {{"living", "stopped", "", {"out-living"}},
                    {"study", "playing", "B", {"out-study"}},
                    {"kitchen", "loading", "A", {"out-kitchen"}}};
    TEST_ASSERT_EQUAL_STRING("kitchen", follow(moving, "", current, mem, 2500).c_str());
    Zones playing = {{"living", "stopped", "", {"out-living"}},
                     {"study", "playing", "B", {"out-study"}},
                     {"kitchen", "playing", "A", {"out-kitchen"}}};
    TEST_ASSERT_EQUAL_STRING("kitchen", follow(playing, "", current, mem, 3000).c_str());
    TEST_ASSERT_EQUAL(0, mem.movedAt);
    TEST_ASSERT_EQUAL_STRING("kitchen", follow(playing, "", current, mem, 60000).c_str());   // rule 3 now
}

void test_a_pin_moves_with_the_music() {
    Memory mem;
    String current = "living";
    Zones zones = {{"living", "playing", "A", {"out-living"}}, {"kitchen", "stopped", "", {"out-kitchen"}}};
    follow(zones, "living", current, mem, 1000);
    net::pick::moved(mem, "kitchen", 2000);
    Choice c = pickOf(zones, "living", current, mem, 2100);
    TEST_ASSERT_EQUAL(1, c.index);
    TEST_ASSERT_TRUE(c.pinned);
    TEST_ASSERT_EQUAL_STRING("kitchen", c.newPin.c_str());
}

// The kitchen never started (or the server refused and nobody cancelled): after the grace the
// usual rules choose again.
void test_a_move_that_never_starts_is_given_up() {
    Memory mem;
    String current = "living";
    Zones zones = {{"living", "stopped", "", {"out-living"}},
                   {"study", "playing", "B", {"out-study"}},
                   {"kitchen", "stopped", "", {"out-kitchen"}}};
    net::pick::moved(mem, "kitchen", 1000);
    TEST_ASSERT_EQUAL_STRING("kitchen", follow(zones, "", current, mem, 1000 + MOVE_GRACE_MS - 1).c_str());
    TEST_ASSERT_EQUAL_STRING("study", follow(zones, "", current, mem, 1000 + MOVE_GRACE_MS).c_str());
    net::pick::moved(mem, "kitchen", 20000);
    net::pick::cancelMove(mem);
    TEST_ASSERT_EQUAL_STRING("study", follow(zones, "", current, mem, 20001).c_str());
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_an_empty_list_follows_nothing);
    RUN_TEST(test_the_pinned_zone_wins);
    RUN_TEST(test_auto_follows_the_first_playing_zone);
    RUN_TEST(test_a_paused_zone_is_kept_a_while_then_left_for_one_that_plays);
    RUN_TEST(test_playing_again_restarts_the_pause_hold);
    RUN_TEST(test_a_stopped_zone_is_left_for_one_that_plays);
    RUN_TEST(test_a_grouped_zone_is_followed_into_its_group_and_the_pin_moves);
    RUN_TEST(test_the_successor_arriving_in_a_later_message_is_still_found);
    RUN_TEST(test_after_the_grace_the_lost_zone_is_forgotten);
    RUN_TEST(test_auto_follows_a_split_into_the_first_outputs_zone);
    RUN_TEST(test_the_music_moved_elsewhere_is_followed_there);
    RUN_TEST(test_a_pin_moves_with_the_music);
    RUN_TEST(test_a_move_that_never_starts_is_given_up);
    return UNITY_END();
}
