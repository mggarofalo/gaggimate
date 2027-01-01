// Unit tests: how a pre-brew warning is drawn and whether a brew asks first.
// Host-side, no ESP32/Arduino runtime — pio test -e native -f test_warning_policy.

#include <initializer_list>
#include <unity.h>

#include "display/core/WarningPolicy.h"

using warning_policy::Kind;
using warning_policy::LEVEL_ASKS;
using warning_policy::LEVEL_OFF;
using warning_policy::LEVEL_SHOWN;
using warning_policy::Tone;
using warning_policy::treat;
using warning_policy::Treatment;

void setUp() {}
void tearDown() {}

static void assertTreatment(Tone tone, bool asks, Treatment actual) {
    TEST_ASSERT_TRUE(tone == warning_policy::tone(actual));
    TEST_ASSERT_EQUAL(asks, warning_policy::asks(actual));
    TEST_ASSERT_EQUAL(tone != Tone::Hidden, warning_policy::shown(actual));
}

// The five treatments there are, by name.
void test_each_kind_and_level_has_its_treatment() {
    TEST_ASSERT_TRUE(Treatment::Hidden == treat(Kind::Condition, LEVEL_OFF, true));
    TEST_ASSERT_TRUE(Treatment::Warn == treat(Kind::Condition, LEVEL_SHOWN, true));
    TEST_ASSERT_TRUE(Treatment::Error == treat(Kind::Condition, LEVEL_ASKS, true));
    TEST_ASSERT_TRUE(Treatment::Hidden == treat(Kind::Reminder, LEVEL_OFF, true));
    TEST_ASSERT_TRUE(Treatment::Reminder == treat(Kind::Reminder, LEVEL_SHOWN, true));
    TEST_ASSERT_TRUE(Treatment::ReminderAsking == treat(Kind::Reminder, LEVEL_ASKS, true));
}

// Upstream's table, which every warning but the fork's reminder keeps: ignore, warn, error.
void test_a_condition_is_treated_as_upstream_treats_a_warning() {
    assertTreatment(Tone::Hidden, false, treat(Kind::Condition, LEVEL_OFF, true));
    assertTreatment(Tone::Warn, false, treat(Kind::Condition, LEVEL_SHOWN, true));
    assertTreatment(Tone::Error, true, treat(Kind::Condition, LEVEL_ASKS, true));
}

// The same three levels, and never a fault's colour.
void test_a_reminder_asks_without_being_an_error() {
    assertTreatment(Tone::Hidden, false, treat(Kind::Reminder, LEVEL_OFF, true));
    assertTreatment(Tone::Reminder, false, treat(Kind::Reminder, LEVEL_SHOWN, true));
    assertTreatment(Tone::Reminder, true, treat(Kind::Reminder, LEVEL_ASKS, true));
}

void test_what_is_not_active_is_hidden_and_asks_nothing() {
    for (const Kind kind : {Kind::Condition, Kind::Reminder}) {
        for (const int level : {LEVEL_OFF, LEVEL_SHOWN, LEVEL_ASKS})
            assertTreatment(Tone::Hidden, false, treat(kind, level, false));
    }
}

// Upstream tests the level for equality, so a stored level that is none of the three shows nothing and asks nothing.
void test_a_level_that_is_none_of_the_three_hides() {
    for (const Kind kind : {Kind::Condition, Kind::Reminder}) {
        assertTreatment(Tone::Hidden, false, treat(kind, -1, true));
        assertTreatment(Tone::Hidden, false, treat(kind, 3, true));
        assertTreatment(Tone::Hidden, false, treat(kind, 255, true));
    }
}

// The stored numbers are upstream's WarningLevel: a setting saved before the reminder was a reminder means the same.
void test_the_levels_are_the_stored_numbers() {
    TEST_ASSERT_EQUAL_INT(0, LEVEL_OFF);
    TEST_ASSERT_EQUAL_INT(1, LEVEL_SHOWN);
    TEST_ASSERT_EQUAL_INT(2, LEVEL_ASKS);
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_each_kind_and_level_has_its_treatment);
    RUN_TEST(test_a_condition_is_treated_as_upstream_treats_a_warning);
    RUN_TEST(test_a_reminder_asks_without_being_an_error);
    RUN_TEST(test_what_is_not_active_is_hidden_and_asks_nothing);
    RUN_TEST(test_a_level_that_is_none_of_the_three_hides);
    RUN_TEST(test_the_levels_are_the_stored_numbers);
    return UNITY_END();
}
