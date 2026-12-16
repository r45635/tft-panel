#include <ArduinoJson.h>
#include <net/heos.h>
#include <unity.h>

using namespace net::heos;

void setUp() {}
void tearDown() {}

void test_commands_are_spelled_as_the_players_expect() {
    TEST_ASSERT_EQUAL_STRING("heos://system/register_for_change_events?enable=on\r\n",
                             command("system/register_for_change_events", "enable=on").c_str());
    TEST_ASSERT_EQUAL_STRING("heos://player/get_players\r\n", command("player/get_players").c_str());
    TEST_ASSERT_EQUAL_STRING("heos://player/get_play_state?pid=-1428708007\r\n",
                             playerCommand("player/get_play_state", -1428708007LL).c_str());
    TEST_ASSERT_EQUAL_STRING("heos://player/set_volume?pid=12&level=30\r\n",
                             playerCommand("player/set_volume", 12, "level=30").c_str());
}

void test_message_values() {
    String m = "pid=-1428708007&state=play";
    TEST_ASSERT_EQUAL_STRING("-1428708007", messageValue(m, "pid").c_str());
    TEST_ASSERT_EQUAL_STRING("play", messageValue(m, "state").c_str());
    TEST_ASSERT_EQUAL_STRING("", messageValue(m, "level").c_str());
    TEST_ASSERT_EQUAL_STRING("", messageValue("", "pid").c_str());
    // A key that is the tail of another ("id" in "pid") is not it.
    TEST_ASSERT_EQUAL_STRING("", messageValue(m, "id").c_str());
    TEST_ASSERT_EQUAL(-1428708007LL, pidFrom(messageValue(m, "pid")));
}

// Answers as a Denon DNP-2000NE spells them.
void test_reply_header_and_pending() {
    JsonDocument doc;
    deserializeJson(doc, "{\"heos\": {\"command\": \"player/get_play_state\", \"result\": \"success\", "
                         "\"message\": \"pid=5&state=pause\"}}");
    Reply r = reply(doc.as<JsonVariantConst>());
    TEST_ASSERT_TRUE(r.success);
    TEST_ASSERT_FALSE(r.pending);
    TEST_ASSERT_FALSE(r.isEvent());
    TEST_ASSERT_EQUAL_STRING("player/get_play_state", r.command.c_str());
    TEST_ASSERT_EQUAL_STRING("pause", messageValue(r.message, "state").c_str());

    deserializeJson(doc, "{\"heos\": {\"command\": \"player/play_next\", \"result\": \"success\", "
                         "\"message\": \"command under process&pid=5\"}}");
    TEST_ASSERT_TRUE(reply(doc.as<JsonVariantConst>()).pending);

    deserializeJson(doc, "{\"heos\": {\"command\": \"player/play_next\", \"result\": \"fail\", "
                         "\"message\": \"eid=13&text=Not Available\"}}");
    r = reply(doc.as<JsonVariantConst>());
    TEST_ASSERT_FALSE(r.success);
    TEST_ASSERT_EQUAL_STRING("Not Available", failureText(r).c_str());

    deserializeJson(doc, "{\"heos\": {\"command\": \"event/player_state_changed\", \"message\": \"pid=5&state=play\"}}");
    TEST_ASSERT_TRUE(reply(doc.as<JsonVariantConst>()).isEvent());
}

void test_players_payload() {
    JsonDocument doc;
    deserializeJson(doc, "{\"heos\": {\"command\": \"player/get_players\", \"result\": \"success\", \"message\": \"\"},"
                         "\"payload\": [{\"name\": \"Denon DNP-2000NE\", \"pid\": -1428708007, \"model\": \"Denon DNP-2000NE\","
                         "\"version\": \"3.34.620\", \"ip\": \"192.168.2.50\", \"network\": \"wired\", \"lineout\": 0},"
                         "{\"name\": \"Cuisine\", \"pid\": 77, \"model\": \"Denon Home 250\", \"ip\": \"192.168.2.51\"},"
                         "{\"pid\": 78}]}");
    std::vector<Player> p = players(doc["payload"]);
    TEST_ASSERT_EQUAL(2, (int)p.size());   // the nameless one is dropped
    TEST_ASSERT_EQUAL(-1428708007LL, p[0].pid);
    TEST_ASSERT_EQUAL_STRING("Denon DNP-2000NE", p[0].name.c_str());
    TEST_ASSERT_EQUAL_STRING("192.168.2.51", p[1].ip.c_str());
}

void test_media_song_and_station() {
    JsonDocument doc;
    deserializeJson(doc, "{\"payload\": {\"type\": \"song\", \"song\": \"Hallelujah\", \"album\": \"Various Positions\","
                         "\"artist\": \"Leonard Cohen\", \"image_url\": \"https://i.scdn.co/image/abc\","
                         "\"album_id\": \"x\", \"mid\": \"spotify:track:1\", \"qid\": 1, \"sid\": 4}}");
    Media m = media(doc["payload"]);
    TEST_ASSERT_TRUE(m.present());
    TEST_ASSERT_EQUAL_STRING("Hallelujah", m.title.c_str());
    TEST_ASSERT_EQUAL_STRING("Leonard Cohen", m.artist.c_str());
    TEST_ASSERT_EQUAL_STRING("Various Positions", m.album.c_str());
    TEST_ASSERT_EQUAL_STRING("https://i.scdn.co/image/abc", m.imageUrl.c_str());
    TEST_ASSERT_EQUAL_STRING("Spotify", serviceName(m.sid));

    deserializeJson(doc, "{\"payload\": {\"type\": \"station\", \"song\": \"\", \"station\": \"FIP\", \"album\": \"\","
                         "\"artist\": \"\", \"image_url\": \"http://cdn/fip.png\", \"sid\": 3}}");
    m = media(doc["payload"]);
    TEST_ASSERT_TRUE(m.present());
    TEST_ASSERT_EQUAL_STRING("FIP", m.title.c_str());
    TEST_ASSERT_EQUAL_STRING("TuneIn", serviceName(m.sid));

    deserializeJson(doc, "{\"payload\": {\"type\": \"\", \"song\": \"\", \"station\": \"\"}}");
    TEST_ASSERT_FALSE(media(doc["payload"]).present());
    TEST_ASSERT_EQUAL_STRING("", serviceName(999));
}

void test_states_and_progress() {
    TEST_ASSERT_EQUAL_STRING("playing", panelState("play"));
    TEST_ASSERT_EQUAL_STRING("paused", panelState("pause"));
    TEST_ASSERT_EQUAL_STRING("stopped", panelState("stop"));
    TEST_ASSERT_EQUAL_STRING("stopped", panelState(""));
    Progress p;
    TEST_ASSERT_TRUE(progress("pid=-5&cur_pos=12345&duration=240000", p));
    TEST_ASSERT_EQUAL(-5LL, p.pid);
    TEST_ASSERT_EQUAL_UINT32(12345, p.positionMs);
    TEST_ASSERT_EQUAL_UINT32(240000, p.durationMs);
    TEST_ASSERT_TRUE(progress("pid=5&cur_pos=0", p));   // a stream with no known length
    TEST_ASSERT_EQUAL_UINT32(0, p.durationMs);
    TEST_ASSERT_FALSE(progress("pid=5&state=play", p));
}

void test_spotify_cover_at_300_px() {
    TEST_ASSERT_EQUAL_STRING("https://i.scdn.co/image/ab67616d00001e027f405bc5073414aa55025101",
                             net::heos::spotifyCover300("https://i.scdn.co/image/ab67616d0000b2737f405bc5073414aa55025101").c_str());
    // A podcast's picture, a local album-art server, an odd length: unchanged.
    const char *same[] = {"https://i.scdn.co/image/ab6765630000ba8a79542c833e6f0e8a2a903e44",
                          "http://192.168.2.34:8015/local-server/albumart/513cf4f65113ec17224248986beaf75e",
                          "https://i.scdn.co/image/ab67616d0000b2737f405bc5", ""};
    for (const char *u : same) TEST_ASSERT_EQUAL_STRING(u, net::heos::spotifyCover300(u).c_str());
}

void test_play_stream_encodes_the_url() {
    using namespace net::heos;
    TEST_ASSERT_EQUAL_STRING("heos://browse/play_stream?pid=-724978990&url=http://radio.example/live.mp3\r\n",
                             playStream(-724978990, "http://radio.example/live.mp3").c_str());
    // The CLI's own separators inside the URL are encoded, the rest left as typed.
    TEST_ASSERT_EQUAL_STRING("heos://browse/play_stream?pid=7&url=https://r.example/s?a%3D1%26b%3D2%2520x%20y\r\n",
                             playStream(7, "https://r.example/s?a=1&b=2%20x y").c_str());
}

void test_inputs_and_the_servers_own_stream() {
    using namespace net::heos;
    Media tv;
    tv.sid = 1027;
    tv.mid = "inputs/hdmi_in_1";
    tv.title = "Denon Home Sound Bar 550 - HDMI In";
    TEST_ASSERT_TRUE(isInput(tv));
    TEST_ASSERT_EQUAL_STRING("TV / input", via(tv).c_str());
    Media bt = tv;
    bt.mid = "inputs/bluetooth";
    TEST_ASSERT_FALSE(isInput(bt));   // a phone playing music
    TEST_ASSERT_EQUAL_STRING("Bluetooth", via(bt).c_str());

    std::vector<ServerTrack> server = {{"I Wanna Dance with Somebody (Who Loves Me)", "Whitney Houston"},
                                       {"Try Too Hard", "P!nk"}};
    Media roon;   // what the Denon Home 150 reported while the server played to it
    roon.sid = 1024;
    roon.title = "Try Too Hard";
    roon.artist = "P!nk";
    TEST_ASSERT_TRUE(fromServer(roon, server));
    TEST_ASSERT_FALSE(isInput(roon));
    Media spotify = roon;   // the same song from Spotify is another source
    spotify.sid = 4;
    TEST_ASSERT_FALSE(fromServer(spotify, server));
    TEST_ASSERT_EQUAL_STRING("Spotify", via(spotify).c_str());
    Media other = roon;
    other.title = "Another Song";
    TEST_ASSERT_FALSE(fromServer(other, server));
    TEST_ASSERT_FALSE(fromServer(roon, {}));
    TEST_ASSERT_EQUAL_STRING("", via(roon).c_str());
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_commands_are_spelled_as_the_players_expect);
    RUN_TEST(test_message_values);
    RUN_TEST(test_reply_header_and_pending);
    RUN_TEST(test_players_payload);
    RUN_TEST(test_media_song_and_station);
    RUN_TEST(test_states_and_progress);
    RUN_TEST(test_spotify_cover_at_300_px);
    RUN_TEST(test_inputs_and_the_servers_own_stream);
    RUN_TEST(test_play_stream_encodes_the_url);
    return UNITY_END();
}
