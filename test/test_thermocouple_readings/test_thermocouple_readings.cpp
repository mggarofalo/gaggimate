// Unit tests: what the thermocouple loop does with the samples it reads (failed-read window, filter, trip).
// Host-side, no ESP32/Arduino runtime — pio test -e native -f test_thermocouple_readings.

#include <unity.h>

#include "peripherals/ThermocoupleReadings.h"

namespace {

// Feed the same sample until the filter has settled on it.
void settle(ThermocoupleReadings &readings, float sample, int samples = 60) {
    for (int i = 0; i < samples; i++)
        readings.accept(sample);
}

} // namespace

void setUp() {}
void tearDown() {}

void test_the_window_is_20_reads_and_half_may_fail() {
    TEST_ASSERT_EQUAL(20, MAX31855_ERROR_WINDOW);
    TEST_ASSERT_EQUAL(10, MAX31855_MAX_ERRORS);
}

void test_new_readings_are_in_the_error_state_until_a_good_sample() {
    ThermocoupleReadings readings;
    TEST_ASSERT_TRUE(readings.isErrorState());
    TEST_ASSERT_EQUAL_FLOAT(0.0f, readings.temperature());
    TEST_ASSERT_FALSE(readings.sensorFailed());

    TEST_ASSERT_TRUE(readings.accept(100.0f));
    TEST_ASSERT_FALSE(readings.isErrorState());
}

// The filter starts at 0 and takes a fifth of each new sample.
void test_good_samples_are_filtered() {
    ThermocoupleReadings readings;
    readings.accept(100.0f);
    TEST_ASSERT_EQUAL_FLOAT(20.0f, readings.temperature());
    readings.accept(100.0f);
    TEST_ASSERT_EQUAL_FLOAT(36.0f, readings.temperature());
    settle(readings, 100.0f);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 100.0f, readings.temperature());
}

void test_a_failed_read_leaves_the_temperature_alone() {
    ThermocoupleReadings readings;
    settle(readings, 93.0f);
    const float before = readings.temperature();
    for (float failed : {0.0f, -1.0f, -999.0f}) {
        TEST_ASSERT_FALSE(readings.accept(failed));
        TEST_ASSERT_EQUAL_FLOAT(before, readings.temperature());
    }
    TEST_ASSERT_EQUAL(3, readings.failedReads());
    TEST_ASSERT_FALSE(readings.isErrorState());
    TEST_ASSERT_FALSE(readings.sensorFailed());
}

void test_half_the_window_failing_is_an_error_and_stops_the_loop() {
    ThermocoupleReadings readings;
    settle(readings, 93.0f);
    for (int i = 0; i < MAX31855_MAX_ERRORS - 1; i++)
        readings.accept(0.0f);
    TEST_ASSERT_FALSE(readings.isErrorState());
    TEST_ASSERT_FALSE(readings.sensorFailed());

    readings.accept(0.0f);
    TEST_ASSERT_TRUE(readings.isErrorState());
    TEST_ASSERT_TRUE(readings.sensorFailed());
    TEST_ASSERT_EQUAL_FLOAT(0.0f, readings.temperature());
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 93.0f, readings.filteredTemperature());
}

void test_failed_reads_leave_the_window_after_20_samples() {
    ThermocoupleReadings readings;
    settle(readings, 93.0f);
    for (int i = 0; i < MAX31855_MAX_ERRORS - 1; i++)
        readings.accept(0.0f);
    TEST_ASSERT_EQUAL(9, readings.failedReads());
    for (int i = 0; i < MAX31855_ERROR_WINDOW - 9; i++)
        readings.accept(93.0f);
    TEST_ASSERT_EQUAL(9, readings.failedReads());
    readings.accept(93.0f);
    TEST_ASSERT_EQUAL(8, readings.failedReads());
    settle(readings, 93.0f, MAX31855_ERROR_WINDOW);
    TEST_ASSERT_EQUAL(0, readings.failedReads());
}

// The trip compares the filtered temperature, not the sample.
void test_a_filtered_temperature_above_170_trips() {
    ThermocoupleReadings readings;
    settle(readings, 169.0f);
    TEST_ASSERT_FALSE(readings.overTemperature());

    readings.accept(173.0f); // filtered 169.8
    TEST_ASSERT_FALSE(readings.overTemperature());
    readings.accept(173.0f); // filtered 170.44
    TEST_ASSERT_TRUE(readings.overTemperature());
    // Over temperature is neither the sensor's error state nor a failed sensor: readings go on and are published.
    TEST_ASSERT_FALSE(readings.isErrorState());
    TEST_ASSERT_FALSE(readings.sensorFailed());
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 170.44f, readings.temperature());
}

void test_the_temperature_follows_a_cooling_boiler_after_a_trip() {
    ThermocoupleReadings readings;
    settle(readings, 172.0f);
    TEST_ASSERT_TRUE(readings.overTemperature());

    float previous = readings.temperature();
    for (int i = 0; i < 60; i++) {
        TEST_ASSERT_TRUE(readings.accept(120.0f));
        TEST_ASSERT_TRUE(readings.temperature() < previous);
        previous = readings.temperature();
    }
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 120.0f, readings.temperature());
}

void test_the_temperature_follows_a_boiler_that_keeps_heating_after_a_trip() {
    ThermocoupleReadings readings;
    settle(readings, 171.0f);
    TEST_ASSERT_TRUE(readings.overTemperature());

    settle(readings, 185.0f);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 185.0f, readings.temperature());
}

// Nothing measured after the trip clears it: not a fall below the limit, not room temperature, not failed reads.
void test_the_trip_holds_while_readings_fall() {
    ThermocoupleReadings readings;
    settle(readings, 171.0f);
    TEST_ASSERT_TRUE(readings.overTemperature());

    for (float sample : {169.0f, 150.0f, 93.0f, 20.0f, 1.0f, 0.0f, -5.0f, 20.0f}) {
        for (int i = 0; i < 8; i++) {
            readings.accept(sample);
            TEST_ASSERT_TRUE(readings.overTemperature());
        }
    }
    TEST_ASSERT_TRUE(readings.temperature() < 170.0f);
}

// A thermocouple that dies after the trip stops being read, as it would have before the trip.
void test_failed_reads_after_a_trip_still_fail_the_sensor() {
    ThermocoupleReadings readings;
    settle(readings, 171.0f);
    for (int i = 0; i < MAX31855_MAX_ERRORS; i++) {
        TEST_ASSERT_FALSE(readings.sensorFailed());
        readings.accept(0.0f);
    }
    TEST_ASSERT_TRUE(readings.sensorFailed());
    TEST_ASSERT_TRUE(readings.overTemperature());
    TEST_ASSERT_TRUE(readings.isErrorState());
    TEST_ASSERT_EQUAL_FLOAT(0.0f, readings.temperature());
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_the_window_is_20_reads_and_half_may_fail);
    RUN_TEST(test_new_readings_are_in_the_error_state_until_a_good_sample);
    RUN_TEST(test_good_samples_are_filtered);
    RUN_TEST(test_a_failed_read_leaves_the_temperature_alone);
    RUN_TEST(test_half_the_window_failing_is_an_error_and_stops_the_loop);
    RUN_TEST(test_failed_reads_leave_the_window_after_20_samples);
    RUN_TEST(test_a_filtered_temperature_above_170_trips);
    RUN_TEST(test_the_temperature_follows_a_cooling_boiler_after_a_trip);
    RUN_TEST(test_the_temperature_follows_a_boiler_that_keeps_heating_after_a_trip);
    RUN_TEST(test_the_trip_holds_while_readings_fall);
    RUN_TEST(test_failed_reads_after_a_trip_still_fail_the_sensor);
    return UNITY_END();
}
