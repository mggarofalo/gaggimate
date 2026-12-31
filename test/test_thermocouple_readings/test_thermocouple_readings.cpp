// Unit tests: what the thermocouple loop does with the samples it reads (failed-read window, filter, trip).
// Host-side, no ESP32/Arduino runtime — pio test -e native -f test_thermocouple_readings.

#include <unity.h>

#include <cmath>
#include <limits>

#include "peripherals/ThermocoupleReadings.h"

namespace {

// Feed the same sample until the filter has settled on it.
void settle(ThermocoupleReadings &readings, float sample, int samples = 60) {
    for (int i = 0; i < samples; i++)
        readings.accept(sample);
}

constexpr float NOT_A_NUMBER = std::numeric_limits<float>::quiet_NaN();
constexpr float INF = std::numeric_limits<float>::infinity();

// Runs cycles of the thermocouple loop and counts what each one did.
struct CycleCounts {
    int reads = 0;
    int temperatures = 0;
    int faults = 0;
    float lastTemperature = 0.0f;
};

CycleCounts runCycle(ThermocoupleReadings &readings, float sample) {
    CycleCounts counts;
    runThermocoupleCycle(
        readings,
        [&] {
            counts.reads++;
            return sample;
        },
        [&](float filtered) {
            counts.temperatures++;
            counts.lastTemperature = filtered;
        },
        [&] { counts.faults++; });
    return counts;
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

// The first good sample is the temperature; each later one moves it a fifth of the way.
void test_good_samples_are_filtered() {
    ThermocoupleReadings readings;
    readings.accept(100.0f);
    TEST_ASSERT_EQUAL_FLOAT(100.0f, readings.temperature());
    readings.accept(110.0f);
    TEST_ASSERT_EQUAL_FLOAT(102.0f, readings.temperature());
    readings.accept(110.0f);
    TEST_ASSERT_EQUAL_FLOAT(103.6f, readings.temperature());
}

// After a restart the first sample is all there is: a boiler already over the limit trips on it.
void test_a_first_sample_above_170_trips_at_once() {
    ThermocoupleReadings readings;
    readings.accept(175.0f);
    TEST_ASSERT_TRUE(readings.overTemperature());
    TEST_ASSERT_EQUAL_FLOAT(175.0f, readings.temperature());
    TEST_ASSERT_EQUAL_FLOAT(175.0f, readings.diagnostics().peakSinceTrip);
}

void test_a_first_sample_at_the_limit_does_not_trip() {
    ThermocoupleReadings readings;
    readings.accept(170.0f);
    TEST_ASSERT_FALSE(readings.overTemperature());
}

// Failed reads do not start the filter: the first good sample after them does.
void test_failed_reads_before_the_first_good_sample_do_not_seed_the_filter() {
    ThermocoupleReadings readings;
    for (float failed : {0.0f, -3.0f, NOT_A_NUMBER}) {
        TEST_ASSERT_FALSE(readings.accept(failed));
        TEST_ASSERT_TRUE(readings.isErrorState());
        TEST_ASSERT_EQUAL_FLOAT(0.0f, readings.temperature());
    }
    TEST_ASSERT_TRUE(readings.accept(95.0f));
    TEST_ASSERT_FALSE(readings.isErrorState());
    TEST_ASSERT_EQUAL_FLOAT(95.0f, readings.temperature());
}

// Positive infinity trips without becoming the temperature, and the first finite sample after it seeds the filter.
void test_an_infinite_first_sample_trips_and_the_next_good_one_seeds_the_filter() {
    ThermocoupleReadings readings;
    readings.accept(INF);
    TEST_ASSERT_TRUE(readings.overTemperature());
    TEST_ASSERT_EQUAL_FLOAT(0.0f, readings.filteredTemperature());
    readings.accept(120.0f);
    TEST_ASSERT_EQUAL_FLOAT(120.0f, readings.filteredTemperature());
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

// A sample that is not a finite number is a failed read like zero: counted, reported as 0, kept out of the filter.
void test_a_sample_that_is_not_finite_is_a_failed_read() {
    ThermocoupleReadings readings;
    settle(readings, 93.0f);
    const float before = readings.filteredTemperature();
    int failed = 0;
    for (float sample : {NOT_A_NUMBER, -INF, INF}) {
        TEST_ASSERT_FALSE(readings.accept(sample));
        TEST_ASSERT_EQUAL(++failed, readings.failedReads());
        TEST_ASSERT_EQUAL_FLOAT(before, readings.filteredTemperature());
        TEST_ASSERT_EQUAL_FLOAT(before, readings.temperature());
        TEST_ASSERT_EQUAL_FLOAT(0.0f, readings.diagnostics().rawTemperature);
        TEST_ASSERT_TRUE(readings.diagnostics().readErrors);
    }
    TEST_ASSERT_FALSE(readings.isErrorState());
    TEST_ASSERT_FALSE(readings.sensorFailed());
}

// The filter must not keep a NaN: the next good sample moves a finite temperature.
void test_a_good_sample_after_nan_is_filtered_as_usual() {
    ThermocoupleReadings readings;
    settle(readings, 93.0f);
    readings.accept(NOT_A_NUMBER);
    TEST_ASSERT_TRUE(readings.accept(98.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 94.0f, readings.temperature());
    settle(readings, 98.0f);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 98.0f, readings.temperature());
}

void test_nan_and_negative_infinity_do_not_trip() {
    ThermocoupleReadings readings;
    settle(readings, 169.0f);
    readings.accept(NOT_A_NUMBER);
    readings.accept(-INF);
    TEST_ASSERT_FALSE(readings.overTemperature());
}

// Positive infinity tripped the latch when it went through the filter, and still trips it on the first sample; the
// heater must not stay on where it went off before. The filter and the peak stay finite.
void test_positive_infinity_trips_and_stays_out_of_the_filter() {
    ThermocoupleReadings readings;
    settle(readings, 93.0f);
    TEST_ASSERT_FALSE(readings.accept(INF));
    TEST_ASSERT_TRUE(readings.overTemperature());
    TEST_ASSERT_TRUE(readings.diagnostics().overTemperature);
    TEST_ASSERT_EQUAL_FLOAT(0.0f, readings.diagnostics().peakSinceTrip);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 93.0f, readings.temperature());

    // Readings go on after the trip, and the peak follows them.
    settle(readings, 120.0f);
    TEST_ASSERT_TRUE(readings.overTemperature());
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 120.0f, readings.temperature());
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 120.0f, readings.diagnostics().peakSinceTrip);
}

void test_ten_samples_that_are_not_finite_fail_the_sensor() {
    for (float sample : {NOT_A_NUMBER, INF, -INF}) {
        ThermocoupleReadings readings;
        settle(readings, 93.0f);
        for (int i = 0; i < MAX31855_MAX_ERRORS; i++) {
            TEST_ASSERT_FALSE(readings.isErrorState());
            readings.accept(sample);
        }
        TEST_ASSERT_TRUE(readings.isErrorState());
        TEST_ASSERT_TRUE(readings.sensorFailed());
        TEST_ASSERT_EQUAL_FLOAT(0.0f, readings.temperature());
        TEST_ASSERT_FLOAT_WITHIN(0.01f, 93.0f, readings.filteredTemperature());
    }
}

// Before any good sample the sensor is in its error state, and samples that are not finite keep it there.
void test_new_readings_stay_in_the_error_state_on_nan() {
    ThermocoupleReadings readings;
    TEST_ASSERT_FALSE(readings.accept(NOT_A_NUMBER));
    TEST_ASSERT_TRUE(readings.isErrorState());
    TEST_ASSERT_EQUAL_FLOAT(0.0f, readings.temperature());
}

void test_a_healthy_cycle_reads_once_and_reports_no_fault() {
    ThermocoupleReadings readings;
    settle(readings, 93.0f);
    const CycleCounts counts = runCycle(readings, 93.0f);
    TEST_ASSERT_EQUAL(1, counts.reads);
    TEST_ASSERT_EQUAL(1, counts.temperatures);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 93.0f, counts.lastTemperature);
    TEST_ASSERT_EQUAL(0, counts.faults);
}

void test_a_cycle_with_a_failed_read_publishes_no_temperature() {
    ThermocoupleReadings readings;
    settle(readings, 93.0f);
    const CycleCounts counts = runCycle(readings, 0.0f);
    TEST_ASSERT_EQUAL(1, counts.reads);
    TEST_ASSERT_EQUAL(0, counts.temperatures);
    TEST_ASSERT_EQUAL(0, counts.faults);
}

// After a trip the loop reads on, and tells the controller again on every cycle.
void test_cycles_after_a_trip_read_and_report_once_each() {
    ThermocoupleReadings readings;
    settle(readings, 180.0f);
    TEST_ASSERT_TRUE(readings.overTemperature());
    for (float sample : {180.0f, 150.0f, 90.0f, 0.0f, 90.0f}) {
        const CycleCounts counts = runCycle(readings, sample);
        TEST_ASSERT_EQUAL(1, counts.reads);
        TEST_ASSERT_EQUAL(1, counts.faults);
    }
}

void test_cycles_after_the_sensor_failed_report_without_reading() {
    ThermocoupleReadings readings;
    settle(readings, 93.0f);
    for (int i = 0; i < MAX31855_MAX_ERRORS; i++)
        readings.accept(0.0f);
    TEST_ASSERT_TRUE(readings.sensorFailed());
    for (int i = 0; i < 5; i++) {
        const CycleCounts counts = runCycle(readings, 93.0f);
        TEST_ASSERT_EQUAL(0, counts.reads);
        TEST_ASSERT_EQUAL(0, counts.temperatures);
        TEST_ASSERT_EQUAL(1, counts.faults);
    }
}

// The shutdown must not wait for the next cycle: the sample that trips the latch is reported in its own cycle.
void test_the_cycle_whose_sample_trips_reports_the_fault() {
    ThermocoupleReadings readings;
    settle(readings, 169.0f);
    TEST_ASSERT_EQUAL(0, runCycle(readings, 169.0f).faults);

    const CycleCounts counts = runCycle(readings, 180.0f); // filtered 171.2
    TEST_ASSERT_TRUE(readings.overTemperature());
    TEST_ASSERT_EQUAL(1, counts.reads);
    TEST_ASSERT_EQUAL(1, counts.temperatures);
    TEST_ASSERT_EQUAL(1, counts.faults);
}

void test_the_cycle_with_an_infinite_sample_reports_the_fault() {
    ThermocoupleReadings readings;
    settle(readings, 93.0f);
    const CycleCounts counts = runCycle(readings, INF);
    TEST_ASSERT_EQUAL(0, counts.temperatures);
    TEST_ASSERT_EQUAL(1, counts.faults);
}

void test_the_cycle_whose_read_fails_the_sensor_reports_the_fault() {
    ThermocoupleReadings readings;
    settle(readings, 93.0f);
    for (int i = 0; i < MAX31855_MAX_ERRORS - 1; i++)
        TEST_ASSERT_EQUAL(0, runCycle(readings, 0.0f).faults);

    const CycleCounts counts = runCycle(readings, 0.0f);
    TEST_ASSERT_TRUE(readings.sensorFailed());
    TEST_ASSERT_EQUAL(1, counts.reads);
    TEST_ASSERT_EQUAL(1, counts.faults);
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_the_window_is_20_reads_and_half_may_fail);
    RUN_TEST(test_new_readings_are_in_the_error_state_until_a_good_sample);
    RUN_TEST(test_good_samples_are_filtered);
    RUN_TEST(test_a_first_sample_above_170_trips_at_once);
    RUN_TEST(test_a_first_sample_at_the_limit_does_not_trip);
    RUN_TEST(test_failed_reads_before_the_first_good_sample_do_not_seed_the_filter);
    RUN_TEST(test_an_infinite_first_sample_trips_and_the_next_good_one_seeds_the_filter);
    RUN_TEST(test_a_failed_read_leaves_the_temperature_alone);
    RUN_TEST(test_half_the_window_failing_is_an_error_and_stops_the_loop);
    RUN_TEST(test_failed_reads_leave_the_window_after_20_samples);
    RUN_TEST(test_a_filtered_temperature_above_170_trips);
    RUN_TEST(test_the_temperature_follows_a_cooling_boiler_after_a_trip);
    RUN_TEST(test_the_temperature_follows_a_boiler_that_keeps_heating_after_a_trip);
    RUN_TEST(test_the_trip_holds_while_readings_fall);
    RUN_TEST(test_failed_reads_after_a_trip_still_fail_the_sensor);
    RUN_TEST(test_a_sample_that_is_not_finite_is_a_failed_read);
    RUN_TEST(test_a_good_sample_after_nan_is_filtered_as_usual);
    RUN_TEST(test_nan_and_negative_infinity_do_not_trip);
    RUN_TEST(test_positive_infinity_trips_and_stays_out_of_the_filter);
    RUN_TEST(test_ten_samples_that_are_not_finite_fail_the_sensor);
    RUN_TEST(test_new_readings_stay_in_the_error_state_on_nan);
    RUN_TEST(test_a_healthy_cycle_reads_once_and_reports_no_fault);
    RUN_TEST(test_a_cycle_with_a_failed_read_publishes_no_temperature);
    RUN_TEST(test_cycles_after_a_trip_read_and_report_once_each);
    RUN_TEST(test_cycles_after_the_sensor_failed_report_without_reading);
    RUN_TEST(test_the_cycle_whose_sample_trips_reports_the_fault);
    RUN_TEST(test_the_cycle_with_an_infinite_sample_reports_the_fault);
    RUN_TEST(test_the_cycle_whose_read_fails_the_sensor_reports_the_fault);
    return UNITY_END();
}
