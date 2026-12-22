// Following redirects (2026-12-22): old feed addresses move from http to https, to another host,
// or answer a relative Location; a token must never follow a redirect to another server.
#include <net/http_redirect.h>
#include <unity.h>

#include <string>

using S = std::string;
namespace rd = net::redirect;

void setUp() {}
void tearDown() {}

void test_which_codes_are_followed() {
    TEST_ASSERT_TRUE(rd::isRedirect(301));
    TEST_ASSERT_TRUE(rd::isRedirect(302));
    TEST_ASSERT_TRUE(rd::isRedirect(303));
    TEST_ASSERT_TRUE(rd::isRedirect(307));
    TEST_ASSERT_TRUE(rd::isRedirect(308));
    TEST_ASSERT_FALSE(rd::isRedirect(200));
    TEST_ASSERT_FALSE(rd::isRedirect(304));   // not modified: nothing to follow
    TEST_ASSERT_FALSE(rd::isRedirect(300));
    TEST_ASSERT_FALSE(rd::isRedirect(-1));
}

void test_an_absolute_location_is_taken_as_is_even_across_schemes() {
    // The case Arduino's HTTPClient refuses: Le Monde's old address.
    TEST_ASSERT_EQUAL_STRING("https://www.lemonde.fr/rss/une.xml",
                             rd::resolve(S("http://www.lemonde.fr/rss/une.xml"),
                                         S("https://www.lemonde.fr/rss/une.xml")).c_str());
    TEST_ASSERT_EQUAL_STRING("https://www.franceinfo.fr/titres.rss",
                             rd::resolve(S("https://www.francetvinfo.fr/titres.rss"),
                                         S("https://www.franceinfo.fr/titres.rss")).c_str());
    TEST_ASSERT_EQUAL_STRING("http://feeds.example.org/a",
                             rd::resolve(S("https://example.org/feed"), S("http://feeds.example.org/a")).c_str());
}

void test_a_path_keeps_the_origin() {
    TEST_ASSERT_EQUAL_STRING("https://www.ladepeche.fr/communes/toulouse,31555/rss.xml",
                             rd::resolve(S("https://www.ladepeche.fr/communes/toulouse,31555.rss"),
                                         S("/communes/toulouse,31555/rss.xml")).c_str());
    TEST_ASSERT_EQUAL_STRING("http://192.168.2.29:8080/new",
                             rd::resolve(S("http://192.168.2.29:8080/old?x=1"), S("/new")).c_str());
}

void test_a_relative_location_is_read_from_the_base_directory() {
    TEST_ASSERT_EQUAL_STRING("https://example.org/news/rss.xml",
                             rd::resolve(S("https://example.org/news/feed?lang=fr"), S("rss.xml")).c_str());
    TEST_ASSERT_EQUAL_STRING("https://example.org/rss.xml", rd::resolve(S("https://example.org"), S("rss.xml")).c_str());
    TEST_ASSERT_EQUAL_STRING("https://example.org/news/feed?lang=en",
                             rd::resolve(S("https://example.org/news/feed?lang=fr"), S("?lang=en")).c_str());
}

void test_a_scheme_relative_location_keeps_the_scheme() {
    TEST_ASSERT_EQUAL_STRING("https://cdn.example.org/feed",
                             rd::resolve(S("https://example.org/feed"), S("//cdn.example.org/feed")).c_str());
    TEST_ASSERT_EQUAL_STRING("http://cdn.example.org/feed",
                             rd::resolve(S("http://example.org/feed"), S("//cdn.example.org/feed")).c_str());
}

void test_what_cannot_be_followed_is_empty() {
    TEST_ASSERT_TRUE(rd::resolve(S("https://example.org/a"), S("")).empty());
    TEST_ASSERT_TRUE(rd::resolve(S("https://example.org/a"), S("   ")).empty());
    TEST_ASSERT_TRUE(rd::resolve(S("https://example.org/a"), S("ftp://example.org/a")).empty());
    TEST_ASSERT_TRUE(rd::resolve(S("https://example.org/a"), S("javascript:alert(1)")).empty());
    TEST_ASSERT_TRUE(rd::resolve(S("https://example.org/a"), S("https://")).empty());
    TEST_ASSERT_TRUE(rd::resolve(S("not a url"), S("/a")).empty());
}

void test_fragments_and_spaces_are_dropped() {
    TEST_ASSERT_EQUAL_STRING("https://example.org/b",
                             rd::resolve(S("https://example.org/a"), S(" /b#top ")).c_str());
    // HTTPClient knows "https" only in lower case.
    TEST_ASSERT_EQUAL_STRING("https://Example.org/B",
                             rd::resolve(S("http://example.org/a"), S("HTTPS://Example.org/B")).c_str());
}

void test_a_token_stays_on_its_origin() {
    TEST_ASSERT_TRUE(rd::sameOrigin(S("https://lyrics.textfromtrack.com/api/get"),
                                    S("https://lyrics.textfromtrack.com/api/search?q=x")));
    TEST_ASSERT_TRUE(rd::sameOrigin(S("https://Example.org/a"), S("https://example.org/b")));
    TEST_ASSERT_FALSE(rd::sameOrigin(S("https://lyrics.textfromtrack.com/a"), S("https://evil.example/a")));
    TEST_ASSERT_FALSE(rd::sameOrigin(S("https://example.org/a"), S("http://example.org/a")));   // never in clear
    TEST_ASSERT_FALSE(rd::sameOrigin(S("https://example.org/a"), S("https://example.org.evil.example/a")));
    TEST_ASSERT_FALSE(rd::sameOrigin(S("http://192.168.2.29:3300/a"), S("http://192.168.2.29:3301/a")));
    TEST_ASSERT_FALSE(rd::sameOrigin(S(""), S("")));
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_which_codes_are_followed);
    RUN_TEST(test_an_absolute_location_is_taken_as_is_even_across_schemes);
    RUN_TEST(test_a_path_keeps_the_origin);
    RUN_TEST(test_a_relative_location_is_read_from_the_base_directory);
    RUN_TEST(test_a_scheme_relative_location_keeps_the_scheme);
    RUN_TEST(test_what_cannot_be_followed_is_empty);
    RUN_TEST(test_fragments_and_spaces_are_dropped);
    RUN_TEST(test_a_token_stays_on_its_origin);
    return UNITY_END();
}
