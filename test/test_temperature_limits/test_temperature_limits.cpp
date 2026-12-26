// Unit tests: the range of boiler targets and sensor offsets the display accepts.
// Host-side, no ESP32/Arduino runtime — pio test -e native -f test_temperature_limits.

#include <unity.h>

#include <cmath>
#include <limits>

#include "display/core/TemperatureLimits.h"

using temperature_limits::boilerSetpoint;
using temperature_limits::clampOffset;
using temperature_limits::clampTarget;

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

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_targets_in_range_are_unchanged);
    RUN_TEST(test_targets_out_of_range_are_clamped);
    RUN_TEST(test_targets_that_are_not_numbers_turn_the_heater_off);
    RUN_TEST(test_offset_is_clamped_both_ways);
    RUN_TEST(test_setpoint_adds_the_offset);
    RUN_TEST(test_setpoint_never_leaves_the_range);
    RUN_TEST(test_offset_never_turns_a_heater_on);
    return UNITY_END();
}
