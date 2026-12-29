// Unit tests: the power the heater publishes.
// Host-side, no ESP32/Arduino runtime — pio test -e native -f test_heater_telemetry.

#include <unity.h>

#include <initializer_list>

#include "peripherals/HeaterTelemetry.h"

void setUp() {}
void tearDown() {}

void test_power_is_zero_when_not_regulating() {
    for (float staleOutput : {0.0f, 40.0f, 100.0f})
        TEST_ASSERT_EQUAL_FLOAT(0.0f, reportedHeaterPower(false, staleOutput));
}

void test_power_is_the_control_output_when_regulating() {
    for (float output : {0.0f, 40.0f, 100.0f})
        TEST_ASSERT_EQUAL_FLOAT(output, reportedHeaterPower(true, output));
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_power_is_zero_when_not_regulating);
    RUN_TEST(test_power_is_the_control_output_when_regulating);
    return UNITY_END();
}
