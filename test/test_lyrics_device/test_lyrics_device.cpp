// Lyrics without an account (decided 2026-12-22): the box on the setup page is the only way the
// panel ever asks a server of ours, and unticking it must leave nothing of ours behind.
#include <net/lyrics_device_rules.h>
#include <unity.h>

#include <string>

using S = std::string;
namespace ld = net::lyricsdevice;

void setUp() {}
void tearDown() {}

void test_the_box_is_exactly_that_address() {
    TEST_ASSERT_TRUE(ld::isTftLyrics(S("https://lyrics.textfromtrack.com")));
    TEST_ASSERT_TRUE(ld::isTftLyrics(S("https://lyrics.textfromtrack.com/")));
    TEST_ASSERT_FALSE(ld::isTftLyrics(S("https://lyrics.textfromtrack.com/abc")));
    TEST_ASSERT_FALSE(ld::isTftLyrics(S("http://lyrics.textfromtrack.com")));
    TEST_ASSERT_FALSE(ld::isTftLyrics(S("https://lrclib.net")));
    TEST_ASSERT_FALSE(ld::isTftLyrics(S("")));
}

void test_a_token_is_asked_only_on_the_opt_in_and_only_once() {
    TEST_ASSERT_TRUE(ld::needsDeviceToken(S("https://lyrics.textfromtrack.com"), S("")));
    TEST_ASSERT_FALSE(ld::needsDeviceToken(S("https://lyrics.textfromtrack.com"), S("tft_dev_abc")));
    TEST_ASSERT_FALSE(ld::needsDeviceToken(S("https://lyrics.textfromtrack.com"), S("tft_pat_mine")));
    TEST_ASSERT_FALSE(ld::needsDeviceToken(S("https://lrclib.net"), S("")));
    TEST_ASSERT_FALSE(ld::needsDeviceToken(S(""), S("")));
    TEST_ASSERT_FALSE(ld::needsDeviceToken(S("none"), S("")));
}

void test_opting_out_removes_the_address_and_the_device_token_only() {
    auto a = ld::optOut(S("https://lyrics.textfromtrack.com"), S("tft_dev_abc"));
    TEST_ASSERT_TRUE(a.url.empty());
    TEST_ASSERT_TRUE(a.token.empty());
    auto b = ld::optOut(S("https://lyrics.textfromtrack.com"), S("tft_pat_mine"));
    TEST_ASSERT_TRUE(b.url.empty());
    TEST_ASSERT_EQUAL_STRING("tft_pat_mine", b.token.c_str());
    auto c = ld::optOut(S("http://192.168.2.29:3300"), S("x"));   // not ours: untouched
    TEST_ASSERT_EQUAL_STRING("http://192.168.2.29:3300", c.url.c_str());
    TEST_ASSERT_EQUAL_STRING("x", c.token.c_str());
    // Another server typed while unticking: the address stays, the device token goes.
    auto d = ld::optOut(S("https://lrclib.net"), S("tft_dev_abc"));
    TEST_ASSERT_EQUAL_STRING("https://lrclib.net", d.url.c_str());
    TEST_ASSERT_TRUE(d.token.empty());
}

void test_retry_honours_retry_after_and_backs_off() {
    TEST_ASSERT_EQUAL_UINT32(3600UL * 1000, ld::retryDelayMs(429, 3600, 0));
    TEST_ASSERT_EQUAL_UINT32(600UL * 1000, ld::retryDelayMs(429, 5, 0));          // at least 10 min
    TEST_ASSERT_EQUAL_UINT32(24UL * 3600 * 1000, ld::retryDelayMs(429, 999999, 0));
    TEST_ASSERT_EQUAL_UINT32(600UL * 1000, ld::retryDelayMs(503, 0, 0));
    TEST_ASSERT_EQUAL_UINT32(1200UL * 1000, ld::retryDelayMs(-1, 0, 1));
    TEST_ASSERT_EQUAL_UINT32(6UL * 3600 * 1000, ld::retryDelayMs(500, 0, 20));    // capped
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_the_box_is_exactly_that_address);
    RUN_TEST(test_a_token_is_asked_only_on_the_opt_in_and_only_once);
    RUN_TEST(test_opting_out_removes_the_address_and_the_device_token_only);
    RUN_TEST(test_retry_honours_retry_after_and_backs_off);
    return UNITY_END();
}
