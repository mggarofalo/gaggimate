// Unit tests: which releases are an update for the controller.
// Host-side, no ESP32/Arduino runtime — pio test -e native -f test_controller_update_policy.

#include <unity.h>

#include "ControllerUpdatePolicy.h"

using controller_update::required;
using controller_update::runsForkBuild;

namespace {

// What from_string() yields for "major.minor.patch" and "major.minor.patch-suffix".
semver_t version(int major, int minor, int patch, const char *suffix = nullptr) {
    return {major, minor, patch, nullptr, const_cast<char *>(suffix)};
}

const semver_t UNKNOWN = version(0, 0, 0); // from_string("") before the controller reports a version

} // namespace

void setUp() {}
void tearDown() {}

// --- a controller on a stock or untagged upstream build: major.minor.patch only ---

void test_fork_release_of_the_same_upstream_version_is_not_an_update_for_a_stock_controller() {
    TEST_ASSERT_FALSE(required(version(1, 10, 0, "fork4"), version(1, 10, 0)));
    TEST_ASSERT_FALSE(required(version(1, 10, 0, "fork10"), version(1, 10, 0)));
}

void test_untagged_upstream_build_is_not_offered_a_fork_release_of_its_version() {
    TEST_ASSERT_FALSE(required(version(1, 10, 0, "fork7"), version(1, 10, 0, "23-g37ae7f67")));
    TEST_ASSERT_FALSE(runsForkBuild(version(1, 10, 0, "23-g37ae7f67")));
    TEST_ASSERT_FALSE(runsForkBuild(version(1, 10, 0)));
}

// --- a controller on a fork build: the display's full comparison ---

void test_fork_controller_is_offered_a_later_fork_release() {
    TEST_ASSERT_TRUE(runsForkBuild(version(1, 10, 0, "fork6")));
    TEST_ASSERT_TRUE(required(version(1, 10, 0, "fork7"), version(1, 10, 0, "fork6")));
    TEST_ASSERT_TRUE(required(version(1, 10, 0, "fork2"), version(1, 10, 0, "fork1")));
}

void test_fork_numbers_compare_as_numbers() {
    TEST_ASSERT_TRUE(required(version(1, 10, 0, "fork10"), version(1, 10, 0, "fork9")));
    TEST_ASSERT_FALSE(required(version(1, 10, 0, "fork9"), version(1, 10, 0, "fork10")));
}

void test_fork_controller_on_the_latest_release_is_not_offered_it() {
    TEST_ASSERT_FALSE(required(version(1, 10, 0, "fork7"), version(1, 10, 0, "fork7")));
}

void test_fork_controller_is_not_offered_an_earlier_release() {
    TEST_ASSERT_FALSE(required(version(1, 10, 0, "fork6"), version(1, 10, 0, "fork7")));
    TEST_ASSERT_FALSE(required(version(1, 10, 0), version(1, 10, 0, "fork7"))); // the plain version sorts below
    TEST_ASSERT_FALSE(required(version(1, 10, 0, "fork9"), version(1, 10, 1, "fork1")));
}

// A build made past a tag (flashed over USB from a branch) is newer than the tag and older than the next one.
void test_fork_controller_built_past_its_tag() {
    const semver_t pastTheTag = version(1, 10, 0, "fork6-3-gabc1234");
    TEST_ASSERT_TRUE(runsForkBuild(pastTheTag));
    TEST_ASSERT_FALSE(required(version(1, 10, 0, "fork6"), pastTheTag));
    TEST_ASSERT_TRUE(required(version(1, 10, 0, "fork7"), pastTheTag));
}

// After an update to fork7 was rolled back the controller reports fork6 again: the release is still offered.
void test_a_release_stays_offered_after_its_update_was_rolled_back() {
    TEST_ASSERT_TRUE(required(version(1, 10, 0, "fork7"), version(1, 10, 0, "fork6")));
}

// --- either kind ---

void test_newer_upstream_version_is_an_update() {
    TEST_ASSERT_TRUE(required(version(1, 10, 1, "fork1"), version(1, 10, 0)));
    TEST_ASSERT_TRUE(required(version(1, 11, 0, "fork1"), version(1, 10, 9)));
    TEST_ASSERT_TRUE(required(version(2, 0, 0), version(1, 99, 99)));
    TEST_ASSERT_TRUE(required(version(1, 10, 1), version(1, 10, 0, "fork9")));
    TEST_ASSERT_TRUE(required(version(1, 10, 1, "fork1"), version(1, 10, 0, "fork6")));
}

void test_equal_versions_are_not_an_update() {
    TEST_ASSERT_FALSE(required(version(1, 10, 0), version(1, 10, 0)));
    TEST_ASSERT_FALSE(required(version(1, 10, 0, "fork4"), version(1, 10, 0, "fork4")));
}

void test_older_release_is_not_an_update() {
    TEST_ASSERT_FALSE(required(version(1, 10, 0, "fork4"), version(1, 10, 1)));
    TEST_ASSERT_FALSE(required(version(1, 9, 9, "fork1"), version(1, 10, 0)));
    TEST_ASSERT_FALSE(required(version(1, 99, 99), version(2, 0, 0)));
}

void test_unknown_controller_version_is_offered_any_release() {
    TEST_ASSERT_TRUE(required(version(1, 10, 0, "fork4"), UNKNOWN));
    TEST_ASSERT_TRUE(required(version(1, 10, 0), UNKNOWN));
}

void test_no_release_checked_yet_is_not_an_update() {
    TEST_ASSERT_FALSE(required(UNKNOWN, version(1, 10, 0)));
    TEST_ASSERT_FALSE(required(UNKNOWN, UNKNOWN));
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_fork_release_of_the_same_upstream_version_is_not_an_update_for_a_stock_controller);
    RUN_TEST(test_untagged_upstream_build_is_not_offered_a_fork_release_of_its_version);
    RUN_TEST(test_fork_controller_is_offered_a_later_fork_release);
    RUN_TEST(test_fork_numbers_compare_as_numbers);
    RUN_TEST(test_fork_controller_on_the_latest_release_is_not_offered_it);
    RUN_TEST(test_fork_controller_is_not_offered_an_earlier_release);
    RUN_TEST(test_fork_controller_built_past_its_tag);
    RUN_TEST(test_a_release_stays_offered_after_its_update_was_rolled_back);
    RUN_TEST(test_newer_upstream_version_is_an_update);
    RUN_TEST(test_equal_versions_are_not_an_update);
    RUN_TEST(test_older_release_is_not_an_update);
    RUN_TEST(test_unknown_controller_version_is_offered_any_release);
    RUN_TEST(test_no_release_checked_yet_is_not_an_update);
    return UNITY_END();
}
