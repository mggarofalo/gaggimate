// Unit tests: the diagnostics the controller reports for the boiler (sensor view, fault bits, trip reason).
// Host-side, no ESP32/Arduino runtime — pio test -e native -f test_boiler_diagnostics.

#include <unity.h>

#include "peripherals/BoilerDiagnostics.h"
#include "peripherals/ThermocoupleReadings.h"

namespace {

void settle(ThermocoupleReadings &readings, float sample, int samples = 60) {
    for (int i = 0; i < samples; i++)
        readings.accept(sample);
}

} // namespace

void setUp() {}
void tearDown() {}

void test_a_sensor_without_diagnostics_reports_nothing() {
    const SensorDiagnostics none;
    TEST_ASSERT_EQUAL_FLOAT(0.0f, none.rawTemperature);
    TEST_ASSERT_EQUAL_FLOAT(0.0f, none.peakSinceTrip);
    TEST_ASSERT_EQUAL_UINT32(0, boilerFaultBits(none));
}

void test_the_fault_bits_have_fixed_values() {
    TEST_ASSERT_EQUAL_UINT32(1, BOILER_FAULT_READ_ERRORS);
    TEST_ASSERT_EQUAL_UINT32(2, BOILER_FAULT_SENSOR_ERROR);
    TEST_ASSERT_EQUAL_UINT32(4, BOILER_FAULT_OVER_TEMPERATURE);

    SensorDiagnostics sensor;
    sensor.readErrors = true;
    TEST_ASSERT_EQUAL_UINT32(1, boilerFaultBits(sensor));
    sensor.overTemperature = true;
    TEST_ASSERT_EQUAL_UINT32(5, boilerFaultBits(sensor));
    sensor.errorState = true;
    TEST_ASSERT_EQUAL_UINT32(7, boilerFaultBits(sensor));
}

void test_the_trip_reasons_have_fixed_values() {
    TEST_ASSERT_EQUAL(0, static_cast<int>(TripReason::None));
    TEST_ASSERT_EQUAL(1, static_cast<int>(TripReason::OverTemperature));
    TEST_ASSERT_EQUAL(2, static_cast<int>(TripReason::SensorFault));
    TEST_ASSERT_EQUAL(3, static_cast<int>(TripReason::AutotuneAbort));
}

void test_the_raw_temperature_is_the_latest_unfiltered_sample() {
    ThermocoupleReadings readings;
    settle(readings, 93.0f);
    readings.accept(95.25f);
    TEST_ASSERT_EQUAL_FLOAT(95.25f, readings.diagnostics().rawTemperature);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 93.45f, readings.temperature());
    TEST_ASSERT_EQUAL_UINT32(0, boilerFaultBits(readings.diagnostics()));
}

void test_a_failed_read_gives_raw_zero_and_the_read_error_bit() {
    ThermocoupleReadings readings;
    settle(readings, 93.0f);
    readings.accept(-999.0f);
    TEST_ASSERT_EQUAL_FLOAT(0.0f, readings.diagnostics().rawTemperature);
    TEST_ASSERT_EQUAL_UINT32(BOILER_FAULT_READ_ERRORS, boilerFaultBits(readings.diagnostics()));

    // The bit stays while the failed read is among the last 20, then clears.
    settle(readings, 93.0f, MAX31855_ERROR_WINDOW - 1);
    TEST_ASSERT_EQUAL_UINT32(BOILER_FAULT_READ_ERRORS, boilerFaultBits(readings.diagnostics()));
    readings.accept(93.0f);
    TEST_ASSERT_EQUAL_UINT32(0, boilerFaultBits(readings.diagnostics()));
}

void test_a_failed_sensor_sets_the_error_bit() {
    ThermocoupleReadings readings;
    settle(readings, 93.0f);
    settle(readings, 0.0f, MAX31855_MAX_ERRORS);
    TEST_ASSERT_EQUAL_UINT32(BOILER_FAULT_READ_ERRORS | BOILER_FAULT_SENSOR_ERROR, boilerFaultBits(readings.diagnostics()));
    TEST_ASSERT_TRUE(sensorTripReason(readings.diagnostics()) == TripReason::SensorFault);
}

void test_a_trip_reports_the_bit_and_the_peak_since() {
    ThermocoupleReadings readings;
    settle(readings, 169.0f);
    TEST_ASSERT_EQUAL_FLOAT(0.0f, readings.diagnostics().peakSinceTrip);

    settle(readings, 176.0f);
    settle(readings, 150.0f);
    const SensorDiagnostics sensor = readings.diagnostics();
    TEST_ASSERT_EQUAL_UINT32(BOILER_FAULT_OVER_TEMPERATURE, boilerFaultBits(sensor));
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 176.0f, sensor.peakSinceTrip);
    TEST_ASSERT_EQUAL_FLOAT(150.0f, sensor.rawTemperature);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 150.0f, readings.temperature());
    TEST_ASSERT_TRUE(sensorTripReason(sensor) == TripReason::OverTemperature);
}

void test_the_first_trip_reason_is_kept() {
    TripRecord trip;
    TEST_ASSERT_TRUE(trip.first() == TripReason::None);
    trip.record(TripReason::OverTemperature);
    trip.record(TripReason::SensorFault);
    trip.record(TripReason::AutotuneAbort);
    trip.record(TripReason::None);
    TEST_ASSERT_TRUE(trip.first() == TripReason::OverTemperature);
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_a_sensor_without_diagnostics_reports_nothing);
    RUN_TEST(test_the_fault_bits_have_fixed_values);
    RUN_TEST(test_the_trip_reasons_have_fixed_values);
    RUN_TEST(test_the_raw_temperature_is_the_latest_unfiltered_sample);
    RUN_TEST(test_a_failed_read_gives_raw_zero_and_the_read_error_bit);
    RUN_TEST(test_a_failed_sensor_sets_the_error_bit);
    RUN_TEST(test_a_trip_reports_the_bit_and_the_peak_since);
    RUN_TEST(test_the_first_trip_reason_is_kept);
    return UNITY_END();
}
