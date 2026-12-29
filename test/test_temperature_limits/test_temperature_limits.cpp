// Unit tests: the range of boiler targets and sensor offsets the display accepts.
// Host-side, no ESP32/Arduino runtime — pio test -e native -f test_temperature_limits.

#include <unity.h>

#include <cmath>
#include <limits>

#include "display/core/TemperatureLimits.h"

using temperature_limits::boilerSetpoint;
using temperature_limits::clampOffset;
using temperature_limits::clampSteamTarget;
using temperature_limits::clampTarget;
using temperature_limits::STEAM_TARGET_CAP;
using temperature_limits::steamTargetToStore;

void setUp() {}
void tearDown() {}

void test_targets_in_range_are_unchanged() {
    TEST_ASSERT_EQUAL_FLOAT(0.0f, clampTarget(0.0f));
    TEST_ASSERT_EQUAL_FLOAT(93.0f, clampTarget(93.0f));
    TEST_ASSERT_EQUAL_FLOAT(92.5f, clampTarget(92.5f));
    TEST_ASSERT_EQUAL_FLOAT(145.0f, clampTarget(145.0f));
    TEST_ASSERT_EQUAL_FLOAT(static_cast<float>(MAX_TEMP), clampTarget(static_cast<float>(MAX_TEMP)));
}

void test_targets_out_of_range_are_clamped() {
    TEST_ASSERT_EQUAL_FLOAT(static_cast<float>(MAX_TEMP), clampTarget(MAX_TEMP + 0.5f));
    TEST_ASSERT_EQUAL_FLOAT(static_cast<float>(MAX_TEMP), clampTarget(5000.0f));
    TEST_ASSERT_EQUAL_FLOAT(static_cast<float>(MIN_TEMP), clampTarget(-20.0f));
}

void test_targets_that_are_not_numbers_turn_the_heater_off() {
    TEST_ASSERT_EQUAL_FLOAT(0.0f, clampTarget(std::nanf("")));
    TEST_ASSERT_EQUAL_FLOAT(0.0f, clampTarget(std::numeric_limits<float>::infinity()));
    TEST_ASSERT_EQUAL_FLOAT(0.0f, clampTarget(-std::numeric_limits<float>::infinity()));
}

void test_offset_is_clamped_both_ways() {
    TEST_ASSERT_EQUAL_INT(0, clampOffset(0));
    TEST_ASSERT_EQUAL_INT(7, clampOffset(7));
    TEST_ASSERT_EQUAL_INT(-7, clampOffset(-7));
    TEST_ASSERT_EQUAL_INT(MAX_TEMPERATURE_OFFSET, clampOffset(1000));
    TEST_ASSERT_EQUAL_INT(-MAX_TEMPERATURE_OFFSET, clampOffset(-1000));
}

void test_setpoint_adds_the_offset() {
    TEST_ASSERT_EQUAL_FLOAT(98.0f, boilerSetpoint(93.0f, 5));
    TEST_ASSERT_EQUAL_FLOAT(90.0f, boilerSetpoint(93.0f, -3));
    TEST_ASSERT_EQUAL_FLOAT(93.0f, boilerSetpoint(93.0f, 0));
}

void test_setpoint_never_leaves_the_range() {
    TEST_ASSERT_EQUAL_FLOAT(static_cast<float>(MAX_TEMP), boilerSetpoint(155.0f, 10));
    TEST_ASSERT_EQUAL_FLOAT(static_cast<float>(MAX_TEMP), boilerSetpoint(9000.0f, 1000));
    TEST_ASSERT_EQUAL_FLOAT(static_cast<float>(MAX_TEMP), boilerSetpoint(static_cast<float>(MAX_TEMP), MAX_TEMPERATURE_OFFSET));
    TEST_ASSERT_EQUAL_FLOAT(0.0f, boilerSetpoint(5.0f, -10));
}

void test_offset_never_turns_a_heater_on() {
    TEST_ASSERT_EQUAL_FLOAT(0.0f, boilerSetpoint(0.0f, 10));
    TEST_ASSERT_EQUAL_FLOAT(0.0f, boilerSetpoint(-5.0f, 10));
    TEST_ASSERT_EQUAL_FLOAT(0.0f, boilerSetpoint(std::nanf(""), 10));
}

void test_steam_target_is_capped() {
    TEST_ASSERT_EQUAL_FLOAT(145.0f, STEAM_TARGET_CAP);
    TEST_ASSERT_TRUE(STEAM_TARGET_CAP <= static_cast<float>(MAX_TEMP));
    TEST_ASSERT_EQUAL_FLOAT(125.0f, clampSteamTarget(125.0f));
    TEST_ASSERT_EQUAL_FLOAT(STEAM_TARGET_CAP, clampSteamTarget(STEAM_TARGET_CAP));
    TEST_ASSERT_EQUAL_FLOAT(STEAM_TARGET_CAP, clampSteamTarget(STEAM_TARGET_CAP + 1.0f)); // the raise button at the cap
    TEST_ASSERT_EQUAL_FLOAT(STEAM_TARGET_CAP, clampSteamTarget(155.0f));
    TEST_ASSERT_EQUAL_FLOAT(STEAM_TARGET_CAP, clampSteamTarget(5000.0f));
    TEST_ASSERT_EQUAL_FLOAT(0.0f, clampSteamTarget(-20.0f));
    TEST_ASSERT_EQUAL_FLOAT(0.0f, clampSteamTarget(std::nanf("")));
}

void test_steam_cap_is_before_the_offset() {
    // Stored 155 with the machine's offset of 8: the controller is told 153, not 160.
    TEST_ASSERT_EQUAL_FLOAT(153.0f, boilerSetpoint(clampSteamTarget(155.0f), 8));
}

void test_other_targets_are_not_capped() { TEST_ASSERT_EQUAL_FLOAT(155.0f, clampTarget(155.0f)); }

void test_a_stored_steam_target_above_the_cap_is_not_rewritten() {
    TEST_ASSERT_EQUAL_INT(155, steamTargetToStore(155, 145)); // writing back the value in use
    TEST_ASSERT_EQUAL_INT(155, steamTargetToStore(155, 146)); // the raise button at the cap
    TEST_ASSERT_EQUAL_INT(155, steamTargetToStore(155, 155));
    TEST_ASSERT_EQUAL_INT(250, steamTargetToStore(250, 160)); // a value from older firmware
}

void test_a_changed_steam_target_is_stored_within_the_cap() {
    TEST_ASSERT_EQUAL_INT(144, steamTargetToStore(155, 144)); // the lower button
    TEST_ASSERT_EQUAL_INT(125, steamTargetToStore(120, 125));
    TEST_ASSERT_EQUAL_INT(145, steamTargetToStore(120, 150));
    TEST_ASSERT_EQUAL_INT(0, steamTargetToStore(120, -5));
    TEST_ASSERT_EQUAL_INT(120, steamTargetToStore(120, 120));
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_targets_in_range_are_unchanged);
    RUN_TEST(test_targets_out_of_range_are_clamped);
    RUN_TEST(test_targets_that_are_not_numbers_turn_the_heater_off);
    RUN_TEST(test_offset_is_clamped_both_ways);
    RUN_TEST(test_setpoint_adds_the_offset);
    RUN_TEST(test_setpoint_never_leaves_the_range);
    RUN_TEST(test_offset_never_turns_a_heater_on);
    RUN_TEST(test_steam_target_is_capped);
    RUN_TEST(test_steam_cap_is_before_the_offset);
    RUN_TEST(test_other_targets_are_not_capped);
    RUN_TEST(test_a_stored_steam_target_above_the_cap_is_not_rewritten);
    RUN_TEST(test_a_changed_steam_target_is_stored_within_the_cap);
    return UNITY_END();
}
