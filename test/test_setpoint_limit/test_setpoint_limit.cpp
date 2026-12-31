// Unit tests: the controller's limit on the boiler setpoints it receives.
// Host-side, no ESP32/Arduino runtime — pio test -e native -f test_setpoint_limit.

#include <unity.h>

#include <cmath>
#include <initializer_list>
#include <limits>

#include "peripherals/SetpointLimit.h"
#include "peripherals/TemperatureSensor.h"

namespace {
constexpr float NOT_A_NUMBER = std::numeric_limits<float>::quiet_NaN();
constexpr float INF = std::numeric_limits<float>::infinity();
} // namespace

void setUp() {}
void tearDown() {}

void test_the_limit_is_160_and_below_the_shutdown_temperature() {
    TEST_ASSERT_EQUAL_FLOAT(160.0f, MAX_BOILER_SETPOINT);
    TEST_ASSERT_TRUE(MAX_BOILER_SETPOINT < MAX_SAFE_TEMP);
}

void test_a_setpoint_in_range_is_used_as_sent() {
    for (float setpoint : {0.0f, 0.5f, 93.0f, 101.0f, 153.0f, 159.99f})
        TEST_ASSERT_EQUAL_FLOAT(setpoint, acceptedBoilerSetpoint(setpoint));
}

void test_a_setpoint_at_the_limit_is_used() { TEST_ASSERT_EQUAL_FLOAT(160.0f, acceptedBoilerSetpoint(160.0f)); }

void test_a_setpoint_above_the_limit_is_held_to_it() {
    for (float setpoint : {160.01f, 163.0f, 170.0f, 500.0f, std::numeric_limits<float>::max()})
        TEST_ASSERT_EQUAL_FLOAT(MAX_BOILER_SETPOINT, acceptedBoilerSetpoint(setpoint));
}

void test_a_setpoint_that_is_not_a_finite_number_means_off() {
    for (float setpoint : {NOT_A_NUMBER, -NOT_A_NUMBER, INF, -INF}) {
        const float accepted = acceptedBoilerSetpoint(setpoint);
        TEST_ASSERT_FALSE(std::isnan(accepted));
        TEST_ASSERT_EQUAL_FLOAT(0.0f, accepted);
    }
}

void test_a_negative_setpoint_means_off() {
    for (float setpoint : {-0.01f, -5.0f, -273.15f, std::numeric_limits<float>::lowest()})
        TEST_ASSERT_EQUAL_FLOAT(0.0f, acceptedBoilerSetpoint(setpoint));
}

// Heater::loop holds the pin off for a setpoint of zero or below; negative zero must not slip past as a number.
void test_negative_zero_means_off() { TEST_ASSERT_TRUE(acceptedBoilerSetpoint(-0.0f) <= 0.0f); }

// Whatever is sent, the result is a finite number from 0 to the limit.
void test_the_result_is_always_within_the_range() {
    for (float setpoint : {NOT_A_NUMBER, INF, -INF, -1.0f, 0.0f, 1e-30f, 80.0f, 160.0f, 161.0f, 1e30f}) {
        const float accepted = acceptedBoilerSetpoint(setpoint);
        TEST_ASSERT_TRUE(std::isfinite(accepted));
        TEST_ASSERT_TRUE(accepted >= 0.0f && accepted <= MAX_BOILER_SETPOINT);
    }
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_the_limit_is_160_and_below_the_shutdown_temperature);
    RUN_TEST(test_a_setpoint_in_range_is_used_as_sent);
    RUN_TEST(test_a_setpoint_at_the_limit_is_used);
    RUN_TEST(test_a_setpoint_above_the_limit_is_held_to_it);
    RUN_TEST(test_a_setpoint_that_is_not_a_finite_number_means_off);
    RUN_TEST(test_a_negative_setpoint_means_off);
    RUN_TEST(test_negative_zero_means_off);
    RUN_TEST(test_the_result_is_always_within_the_range);
    return UNITY_END();
}
