// Unit tests: which Origin headers the display's web server accepts.
// Host-side, no ESP32/Arduino runtime — pio test -e native -f test_origin_policy.

#include <unity.h>

#include "display/core/OriginPolicy.h"

using origin_policy::hostOf;
using origin_policy::isAllowed;

static const std::vector<std::string> DEVICE = {"gaggimate", "gaggimate.local", "192.168.1.50", "4.4.4.1", "localhost", ""};

void setUp() {}
void tearDown() {}

void test_no_origin_passes() { TEST_ASSERT_TRUE(isAllowed("", DEVICE)); }

void test_device_names_and_addresses_pass() {
    TEST_ASSERT_TRUE(isAllowed("http://gaggimate.local", DEVICE));
    TEST_ASSERT_TRUE(isAllowed("http://gaggimate", DEVICE));
    TEST_ASSERT_TRUE(isAllowed("http://192.168.1.50", DEVICE));
    TEST_ASSERT_TRUE(isAllowed("http://4.4.4.1", DEVICE));
}

// The access point's address is listed only while the access point is up (RequestOrigin.h): 4.4.4.1 is a public
// address, and on the home network it is somebody else's.
void test_the_access_point_address_is_refused_when_it_is_not_listed() {
    const std::vector<std::string> onHomeNetwork = {"gaggimate", "gaggimate.local", "192.168.1.50", "", "localhost", ""};
    TEST_ASSERT_FALSE(isAllowed("http://4.4.4.1", onHomeNetwork));
    TEST_ASSERT_TRUE(isAllowed("http://192.168.1.50", onHomeNetwork));
    TEST_ASSERT_TRUE(isAllowed("http://gaggimate.local", onHomeNetwork));
}

void test_host_compare_ignores_case_scheme_and_port() {
    TEST_ASSERT_TRUE(isAllowed("http://GaggiMate.LOCAL", DEVICE));
    TEST_ASSERT_TRUE(isAllowed("http://localhost:8080", DEVICE));
    TEST_ASSERT_TRUE(isAllowed("capacitor://localhost", DEVICE)); // phone app on iOS
    TEST_ASSERT_TRUE(isAllowed("https://gaggimate.local:8443", DEVICE));
}

void test_foreign_origins_are_refused() {
    TEST_ASSERT_FALSE(isAllowed("http://evil.example", DEVICE));
    TEST_ASSERT_FALSE(isAllowed("http://192.168.1.51", DEVICE));
    TEST_ASSERT_FALSE(isAllowed("http://gaggimate.local.evil.example", DEVICE));
    TEST_ASSERT_FALSE(isAllowed("http://evil.example/gaggimate.local", DEVICE));
    TEST_ASSERT_FALSE(isAllowed("http://gaggimate.local@evil.example", DEVICE));
    TEST_ASSERT_FALSE(isAllowed("http://notgaggimate.local", DEVICE));
}

void test_opaque_and_malformed_origins_are_refused() {
    TEST_ASSERT_FALSE(isAllowed("null", DEVICE));
    TEST_ASSERT_FALSE(isAllowed("localhost", DEVICE)); // not an origin: no scheme
    TEST_ASSERT_FALSE(isAllowed("http://", DEVICE));
    TEST_ASSERT_FALSE(isAllowed("http://:80", DEVICE)); // an empty host must not match the empty entry
}

void test_extra_origin_setting_accepts_host_or_full_origin() {
    TEST_ASSERT_TRUE(isAllowed("https://coffee.example.org", {"coffee.example.org"}));
    TEST_ASSERT_TRUE(isAllowed("https://coffee.example.org", {"https://Coffee.Example.org/"}));
    TEST_ASSERT_FALSE(isAllowed("https://coffee.example.org", {""}));
}

void test_host_of() {
    TEST_ASSERT_EQUAL_STRING("a.b", hostOf("http://A.b:81/x").c_str());
    TEST_ASSERT_EQUAL_STRING("a.b", hostOf("a.b").c_str());
    TEST_ASSERT_EQUAL_STRING("[::1]", hostOf("http://[::1]:8080").c_str());
    TEST_ASSERT_EQUAL_STRING("", hostOf("http://[::1").c_str());
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_no_origin_passes);
    RUN_TEST(test_device_names_and_addresses_pass);
    RUN_TEST(test_the_access_point_address_is_refused_when_it_is_not_listed);
    RUN_TEST(test_host_compare_ignores_case_scheme_and_port);
    RUN_TEST(test_foreign_origins_are_refused);
    RUN_TEST(test_opaque_and_malformed_origins_are_refused);
    RUN_TEST(test_extra_origin_setting_accepts_host_or_full_origin);
    RUN_TEST(test_host_of);
    return UNITY_END();
}
