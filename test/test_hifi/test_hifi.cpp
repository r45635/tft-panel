#include <net/hifi.h>
#include <unity.h>

#include <vector>

using namespace net::hifi;

void setUp() {}
void tearDown() {}

// The answer a DNP-2000NE gives (2026-12-08), its profile escaped inside the SOAP body.
const char *PROFILE_ANSWER =
    "<s:Envelope><s:Body><u:GetExternalDeviceProfileResponse xmlns:u=\"urn:schemas-denon-com:service:ACT:1\">"
    "<profile>&lt;externalDeviceProfile&gt;&lt;deviceControl&gt;HIFI_EXTERNAL&lt;/deviceControl&gt;"
    "&lt;deviceType&gt;HIFI&lt;/deviceType&gt;&lt;deviceInput&gt;&lt;/deviceInput&gt;"
    "&lt;availableDeviceInputs&gt;CD,NETWORK&lt;/availableDeviceInputs&gt;&lt;/externalDeviceProfile&gt;</profile>"
    "</u:GetExternalDeviceProfileResponse></s:Body></s:Envelope>";

void test_profile_of_a_player_with_an_amplifier() {
    Profile p = parseProfile(PROFILE_ANSWER);
    TEST_ASSERT_EQUAL_STRING("HIFI_EXTERNAL", p.control.c_str());
    TEST_ASSERT_EQUAL_STRING("HIFI", p.type.c_str());
    TEST_ASSERT_TRUE(p.drivesAmp());
}

void test_profile_without_an_amplifier() {
    TEST_ASSERT_FALSE(parseProfile("<profile>&lt;deviceControl&gt;NONE&lt;/deviceControl&gt;&lt;deviceType&gt;AVR&lt;/deviceType&gt;</profile>").drivesAmp());
    TEST_ASSERT_FALSE(parseProfile("").drivesAmp());
    TEST_ASSERT_FALSE(parseProfile("<html>404</html>").drivesAmp());
}

void test_power_answer() {
    TEST_ASSERT_EQUAL_INT8(1, parsePower("<u:R><devicePower>ON</devicePower></u:R>"));
    TEST_ASSERT_EQUAL_INT8(0, parsePower("<devicePower>OFF</devicePower>"));
    TEST_ASSERT_EQUAL_INT8(-1, parsePower("<faultstring>UPnPError</faultstring>"));
}

// The bodies that switched the DNP-2000NE and its amplifier on and off (2026-12-08).
void test_requests_are_the_ones_that_worked() {
    String player = envelope("SetDevicePowerState", playerArgs(false));
    TEST_ASSERT_NOT_EQUAL(-1, player.indexOf("<u:SetDevicePowerState xmlns:u=\"urn:schemas-denon-com:service:ACT:1\"><devicePower>OFF</devicePower></u:SetDevicePowerState>"));
    Profile p{"HIFI_EXTERNAL", "HIFI"};
    TEST_ASSERT_EQUAL_STRING(
        "<deviceType>HIFI</deviceType><deviceControl>HIFI_EXTERNAL</deviceControl><ipAddress>0.0.0.0</ipAddress><powerState>ON</powerState>",
        ampArgs(p, true).c_str());
}

void test_links_round_trip() {
    std::vector<Link> l = withLink({}, "1701a", "Denon DNP-2000NE", "Denon DNP-2000NE");
    l = withLink(l, "17ff", "Kitchen", "Cuisine");
    std::vector<Link> back = parseLinks(formatLinks(l));
    TEST_ASSERT_EQUAL(2, back.size());
    TEST_ASSERT_EQUAL_STRING("17ff", back[1].outputId.c_str());
    TEST_ASSERT_EQUAL_STRING("Kitchen", back[1].outputName.c_str());
    TEST_ASSERT_EQUAL_STRING("Cuisine", back[1].device.c_str());
}

void test_relinking_and_unlinking() {
    std::vector<Link> l = withLink({}, "a", "A", "One");
    l = withLink(l, "a", "A", "Two");
    TEST_ASSERT_EQUAL(1, l.size());
    TEST_ASSERT_EQUAL_STRING("Two", l[0].device.c_str());
    l = withLink(l, "a", "A", "");
    TEST_ASSERT_EQUAL(0, l.size());
}

void test_malformed_lines_are_skipped() {
    std::vector<Link> l = parseLinks("garbage\n\tno id\tX\nid\tname\t\nok\tName\tDev");
    TEST_ASSERT_EQUAL(1, l.size());
    TEST_ASSERT_EQUAL_STRING("Dev", l[0].device.c_str());
}

void test_a_grouped_zone_finds_its_player_through_any_output() {
    std::vector<Link> l = withLink({}, "dnp", "DNP", "Denon DNP-2000NE");
    TEST_ASSERT_EQUAL_STRING("Denon DNP-2000NE", deviceFor(l, std::vector<String>{"home250", "dnp"}).c_str());
    TEST_ASSERT_EQUAL_STRING("", deviceFor(l, std::vector<String>{"home250"}).c_str());
}

void test_same_name() {
    TEST_ASSERT_TRUE(sameName("Denon DNP-2000NE", "denon dnp2000ne"));
    TEST_ASSERT_FALSE(sameName("Denon 150 R", "DH150-R"));
    TEST_ASSERT_FALSE(sameName("", ""));
}

struct P {
    String name;
};

// The players and zones of the maintainer's network (2026-12-08).
const std::vector<P> HOME = {{"Denon Home 250"}, {"Denon Home Sound Bar 550"}, {"DH150-R"},
                             {"Denon DNP-2000NE"}, {"Cuisine-Denon Home 250 Nathalie"}};

void test_guess_from_names() {
    TEST_ASSERT_EQUAL_STRING("Denon DNP-2000NE", guess("DNP-2000NE", HOME).c_str());
    TEST_ASSERT_EQUAL_STRING("Denon Home 250", guess("Denon Home 250", HOME).c_str());   // exact beats the kitchen's
    TEST_ASSERT_EQUAL_STRING("", guess("Denon 150 R", HOME).c_str());        // named otherwise: link it by hand
    TEST_ASSERT_EQUAL_STRING("", guess("Denon Home", HOME).c_str());         // three players hold it
    TEST_ASSERT_EQUAL_STRING("", guess("System Output", HOME).c_str());
    TEST_ASSERT_EQUAL_STRING("", guess("", HOME).c_str());
}

void test_a_link_beats_the_guess() {
    std::vector<Link> l = withLink({}, "o150", "Denon 150 R", "DH150-R");
    TEST_ASSERT_EQUAL_STRING("DH150-R", deviceForZone(l, std::vector<String>{"o150"}, "Denon 150 R", HOME).c_str());
    TEST_ASSERT_EQUAL_STRING("Denon DNP-2000NE",
                             deviceForZone(l, std::vector<String>{"odnp"}, "DNP-2000NE", HOME).c_str());
}

void test_no_device_overrides_the_guess() {
    std::vector<Link> l = withLink({}, "odnp", "DNP-2000NE", NO_DEVICE);
    TEST_ASSERT_EQUAL_STRING("", deviceForZone(l, std::vector<String>{"odnp"}, "DNP-2000NE", HOME).c_str());
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_profile_of_a_player_with_an_amplifier);
    RUN_TEST(test_profile_without_an_amplifier);
    RUN_TEST(test_power_answer);
    RUN_TEST(test_requests_are_the_ones_that_worked);
    RUN_TEST(test_links_round_trip);
    RUN_TEST(test_relinking_and_unlinking);
    RUN_TEST(test_malformed_lines_are_skipped);
    RUN_TEST(test_a_grouped_zone_finds_its_player_through_any_output);
    RUN_TEST(test_same_name);
    RUN_TEST(test_guess_from_names);
    RUN_TEST(test_a_link_beats_the_guess);
    RUN_TEST(test_no_device_overrides_the_guess);
    return UNITY_END();
}
