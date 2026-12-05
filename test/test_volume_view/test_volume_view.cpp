#include <app/volume_view.h>
#include <unity.h>

#include <vector>

using namespace ui::volview;

struct Out {
    String id, name, volumeType;
    float value = 0, min = 0, max = 0, step = 1;
    bool muted = false;
};
using Outs = std::vector<Out>;

Out number(float v, bool muted = false) { return {"n", "Home", "number", v, 0, 100, 1, muted}; }
Out db(float v, bool muted = false) { return {"d", "Amp", "db", v, -80, 0, 0.5f, muted}; }
Out incremental() { return {"i", "Fixed", "incremental"}; }
Out none() { return {"x", "Line out", ""}; }

void setUp() {}
void tearDown() {}

void test_one_output_shows_its_value_in_its_unit() {
    TEST_ASSERT_EQUAL_STRING("42", barText(Outs{number(42)}).c_str());
    TEST_ASSERT_EQUAL_STRING("-23.5 dB", barText(Outs{db(-23.5f)}).c_str());
    TEST_ASSERT_EQUAL_STRING("", barText(Outs{incremental()}).c_str());
    TEST_ASSERT_EQUAL_STRING("", barText(Outs{}).c_str());
    TEST_ASSERT_EQUAL_STRING("", barText(Outs{none()}).c_str());
}

// A group reads the followed output (the first) and counts the others.
void test_a_group_names_the_followed_output_and_counts_the_rest() {
    TEST_ASSERT_EQUAL_STRING("-23.5 dB +1", barText(Outs{db(-23.5f), number(18)}).c_str());
    TEST_ASSERT_EQUAL_STRING("42 +2", barText(Outs{number(42), db(-10), incremental()}).c_str());
    TEST_ASSERT_EQUAL_STRING("42", barText(Outs{number(42), none()}).c_str());   // no volume: not counted
    TEST_ASSERT_EQUAL_STRING("+1", barText(Outs{incremental(), number(5)}).c_str());
}

// Only the followed output's mute shows in the bar: the others have their own row.
void test_muted_is_the_followed_outputs_alone() {
    TEST_ASSERT_EQUAL_STRING("muted +1", barText(Outs{number(42, true), db(-10)}).c_str());
    TEST_ASSERT_EQUAL_STRING("42 +1", barText(Outs{number(42), db(-10, true)}).c_str());
}

void test_the_followed_output_skips_outputs_without_volume() {
    TEST_ASSERT_EQUAL(1, followed(Outs{none(), db(-3)}));
    TEST_ASSERT_EQUAL(-1, followed(Outs{none()}));
    TEST_ASSERT_EQUAL(-1, followed(Outs{}));
}

void test_the_slider_has_one_position_per_step() {
    Out d = db(-23.5f);
    TEST_ASSERT_EQUAL(160, sliderMax(d));
    TEST_ASSERT_EQUAL(113, sliderPos(d));
    TEST_ASSERT_FLOAT_WITHIN(0.01f, -23.5f, sliderToVolume(d, 113));
    Out n = number(42);
    TEST_ASSERT_EQUAL(100, sliderMax(n));
    TEST_ASSERT_EQUAL(42, sliderPos(n));
    Out zeroStep = number(7);
    zeroStep.step = 0;   // a step the server did not give counts as 1
    TEST_ASSERT_EQUAL(100, sliderMax(zeroStep));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_one_output_shows_its_value_in_its_unit);
    RUN_TEST(test_a_group_names_the_followed_output_and_counts_the_rest);
    RUN_TEST(test_muted_is_the_followed_outputs_alone);
    RUN_TEST(test_the_followed_output_skips_outputs_without_volume);
    RUN_TEST(test_the_slider_has_one_position_per_step);
    return UNITY_END();
}
