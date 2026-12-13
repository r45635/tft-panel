#include <net/zone_group.h>
#include <unity.h>

using net::group::canJoin;
using net::group::joinOutputs;
using net::group::splitOutputs;
using net::group::successor;
struct Z { std::vector<String> outputIds; };
using Ids = std::vector<String>;

void setUp() {}
void tearDown() {}

void assertIds(const Ids &expected, const Ids &got) {
    TEST_ASSERT_EQUAL(expected.size(), got.size());
    for (size_t i = 0; i < expected.size(); i++) TEST_ASSERT_EQUAL_STRING(expected[i].c_str(), got[i].c_str());
}

// Roon keeps the first output's queue: the followed zone's music must go on in the group.
void test_joining_puts_the_followed_zones_outputs_first() {
    assertIds({"out-living", "out-kitchen"}, joinOutputs({"out-living"}, {"out-kitchen"}));
    assertIds({"out-living", "out-office", "out-kitchen", "out-dining"},
              joinOutputs({"out-living", "out-office"}, {"out-kitchen", "out-dining"}));
}

void test_joining_a_zone_already_in_the_group_does_nothing() {
    assertIds({}, joinOutputs({"out-living", "out-kitchen"}, {"out-kitchen"}));
    assertIds({}, joinOutputs({}, {"out-kitchen"}));
    assertIds({}, joinOutputs({"out-living"}, {}));
}

// Grouping and splitting give zones new ids; the followed zone is found again by its outputs.
void test_a_regrouped_zone_is_found_by_its_outputs() {
    std::vector<Z> grouped = {{{"out-tv"}}, {{"out-denon", "out-home"}}};
    TEST_ASSERT_EQUAL(1, successor({"out-denon"}, grouped));              // joined: the group
    std::vector<Z> split = {{{"out-home"}}, {{"out-tv"}}, {{"out-denon"}}};
    TEST_ASSERT_EQUAL(2, successor({"out-denon", "out-home"}, split));    // split: the first output's zone
    TEST_ASSERT_EQUAL(0, successor({"out-gone", "out-home"}, split));     // else any of them
    TEST_ASSERT_EQUAL(-1, successor({"out-gone"}, split));
    TEST_ASSERT_EQUAL(-1, successor({}, split));
}

void test_only_a_group_can_be_split() {
    assertIds({"out-kitchen", "out-dining"}, splitOutputs({"out-kitchen", "out-dining"}));
    assertIds({}, splitOutputs({"out-office"}));
}

// "+ Add to <followed zone>" only where the server says the outputs can share a group.
void test_a_zone_is_offered_only_if_the_server_says_its_outputs_can_join() {
    String living = "out-living out-kitchen out-dining out-office";   // can_group_with_output_ids
    TEST_ASSERT_TRUE(canJoin(living, true, {"out-office"}));
    TEST_ASSERT_TRUE(canJoin(living, true, {"out-kitchen", "out-dining"}));
    TEST_ASSERT_FALSE(canJoin(living, true, {"out-garden"}));                 // another kind of device
    TEST_ASSERT_FALSE(canJoin(living, true, {"out-kitchen", "out-garden"}));  // one output is enough to refuse
    TEST_ASSERT_FALSE(canJoin(living, true, {}));                             // no output to send
}

// A companion that does not pass can_group_with_output_ids on: every zone is offered.
void test_a_source_that_does_not_say_offers_every_zone() {
    TEST_ASSERT_TRUE(canJoin("", false, {"out-garden"}));
    TEST_ASSERT_FALSE(canJoin("", false, {}));
}

// A zone of two outputs can take in only what both of them list: the server groups an output
// with outputs that list it, so one output that cannot is enough to refuse.
void test_a_grouped_zone_can_take_in_only_what_every_output_lists() {
    String both = net::group::groupableByAll(Ids{"out-kitchen out-dining out-office out-garden",
                                                 "out-dining out-kitchen out-office"});
    TEST_ASSERT_TRUE(canJoin(both, true, {"out-office"}));
    TEST_ASSERT_FALSE(canJoin(both, true, {"out-garden"}));   // only the kitchen lists it
    TEST_ASSERT_FALSE(canJoin(both, true, {"out-off"}));      // a prefix is not an id
    TEST_ASSERT_EQUAL_STRING("out-kitchen", net::group::groupableByAll(Ids{"out-kitchen"}).c_str());
}

void test_play_here_is_offered_on_other_zones_when_the_followed_one_has_music() {
    using net::group::canPlayHere;
    TEST_ASSERT_TRUE(canPlayHere("living", "playing", "kitchen"));
    TEST_ASSERT_TRUE(canPlayHere("living", "paused", "kitchen"));
    TEST_ASSERT_TRUE(canPlayHere("living", "loading", "kitchen"));
    TEST_ASSERT_FALSE(canPlayHere("living", "stopped", "kitchen"));   // nothing to move
    TEST_ASSERT_FALSE(canPlayHere("living", "playing", "living"));    // onto itself
    TEST_ASSERT_FALSE(canPlayHere("", "playing", "kitchen"));         // no zone followed yet
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_joining_puts_the_followed_zones_outputs_first);
    RUN_TEST(test_joining_a_zone_already_in_the_group_does_nothing);
    RUN_TEST(test_only_a_group_can_be_split);
    RUN_TEST(test_a_regrouped_zone_is_found_by_its_outputs);
    RUN_TEST(test_a_zone_is_offered_only_if_the_server_says_its_outputs_can_join);
    RUN_TEST(test_a_source_that_does_not_say_offers_every_zone);
    RUN_TEST(test_a_grouped_zone_can_take_in_only_what_every_output_lists);
    RUN_TEST(test_play_here_is_offered_on_other_zones_when_the_followed_one_has_music);
    return UNITY_END();
}
