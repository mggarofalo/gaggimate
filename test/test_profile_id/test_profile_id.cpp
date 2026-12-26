// Unit tests: which profile ids may become file names.
// Host-side, no ESP32/Arduino runtime — pio test -e native -f test_profile_id.

#include <unity.h>

#include <string>

#include "display/core/ProfileId.h"

using profile_id::isValid;

void setUp() {}
void tearDown() {}

void test_generated_and_system_ids_are_valid() {
    TEST_ASSERT_TRUE(isValid("ByeEX1LfaU"));                           // short id
    TEST_ASSERT_TRUE(isValid("3f2b8c1e-9a4d-4e6f-8b7a-1c2d3e4f5a6b")); // UUID
    TEST_ASSERT_TRUE(isValid("descale"));
    TEST_ASSERT_TRUE(isValid("flush"));
    TEST_ASSERT_TRUE(isValid("my_profile-2"));
}

void test_empty_and_null_are_invalid() {
    TEST_ASSERT_FALSE(isValid(""));
    TEST_ASSERT_FALSE(isValid(nullptr));
}

void test_path_characters_are_invalid() {
    TEST_ASSERT_FALSE(isValid("../settings"));
    TEST_ASSERT_FALSE(isValid(".."));
    TEST_ASSERT_FALSE(isValid("a/b"));
    TEST_ASSERT_FALSE(isValid("a\\b"));
    TEST_ASSERT_FALSE(isValid("a.json"));
    TEST_ASSERT_FALSE(isValid("a b"));
    TEST_ASSERT_FALSE(isValid("a%2fb"));
    TEST_ASSERT_FALSE(isValid("caf\xc3\xa9"));
}

void test_length_limit() {
    TEST_ASSERT_TRUE(isValid(std::string(profile_id::MAX_LENGTH, 'a').c_str()));
    TEST_ASSERT_FALSE(isValid(std::string(profile_id::MAX_LENGTH + 1, 'a').c_str()));
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_generated_and_system_ids_are_valid);
    RUN_TEST(test_empty_and_null_are_invalid);
    RUN_TEST(test_path_characters_are_invalid);
    RUN_TEST(test_length_limit);
    return UNITY_END();
}
