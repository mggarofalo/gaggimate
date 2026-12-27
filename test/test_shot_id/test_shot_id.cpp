// Unit tests: which shot ids a shot-history request may carry.
// Host-side, no ESP32/Arduino runtime — pio test -e native -f test_shot_id.

#include <unity.h>

#include "display/core/ShotId.h"

using shot_id::parse;

void setUp() {}
void tearDown() {}

static bool isValid(const char *text) {
    uint32_t id = 0;
    return parse(text, id);
}

void test_numbers_parse_to_their_value() {
    uint32_t id = 99;
    TEST_ASSERT_TRUE(parse("0", id));
    TEST_ASSERT_EQUAL_UINT32(0, id);
    TEST_ASSERT_TRUE(parse("42", id));
    TEST_ASSERT_EQUAL_UINT32(42, id);
    TEST_ASSERT_TRUE(parse("999999999", id)); // MAX_DIGITS
    TEST_ASSERT_EQUAL_UINT32(999999999u, id);
}

void test_padded_id_names_the_same_shot() {
    uint32_t id = 0;
    TEST_ASSERT_TRUE(parse("000042", id));
    TEST_ASSERT_EQUAL_UINT32(42, id);
}

void test_empty_and_null_are_invalid() {
    TEST_ASSERT_FALSE(isValid(""));
    TEST_ASSERT_FALSE(isValid(nullptr));
    TEST_ASSERT_FALSE(isValid("null")); // what a missing JSON field reads as
}

void test_anything_but_digits_is_invalid() {
    TEST_ASSERT_FALSE(isValid("../000042"));
    TEST_ASSERT_FALSE(isValid("1/../2"));
    TEST_ASSERT_FALSE(isValid("abc"));
    TEST_ASSERT_FALSE(isValid("42abc")); // toInt() would have read 42
    TEST_ASSERT_FALSE(isValid("-1"));
    TEST_ASSERT_FALSE(isValid("+1"));
    TEST_ASSERT_FALSE(isValid(" 1"));
    TEST_ASSERT_FALSE(isValid("1 "));
    TEST_ASSERT_FALSE(isValid("1.0"));
    TEST_ASSERT_FALSE(isValid("0x1"));
    TEST_ASSERT_FALSE(isValid("\xd9\xa1")); // a non-ASCII digit
}

void test_too_many_digits_is_invalid() {
    TEST_ASSERT_FALSE(isValid("1000000000"));
    TEST_ASSERT_FALSE(isValid("0000000042"));
}

void test_invalid_text_leaves_the_id_alone() {
    uint32_t id = 7;
    TEST_ASSERT_FALSE(parse("12x", id));
    TEST_ASSERT_EQUAL_UINT32(7, id);
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_numbers_parse_to_their_value);
    RUN_TEST(test_padded_id_names_the_same_shot);
    RUN_TEST(test_empty_and_null_are_invalid);
    RUN_TEST(test_anything_but_digits_is_invalid);
    RUN_TEST(test_too_many_digits_is_invalid);
    RUN_TEST(test_invalid_text_leaves_the_id_alone);
    return UNITY_END();
}
