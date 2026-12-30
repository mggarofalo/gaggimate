// Unit tests: when a temperature sensor's over-temperature latch trips, and that it stays tripped.
// Host-side, no ESP32/Arduino runtime — pio test -e native -f test_over_temperature_latch.

#include <unity.h>

#include <cmath>
#include <initializer_list>
#include <limits>

#include "peripherals/OverTemperatureLatch.h"

namespace {

const float LIMIT = 170.0f;
const float JUST_ABOVE = std::nextafter(LIMIT, std::numeric_limits<float>::infinity());
const float JUST_BELOW = std::nextafter(LIMIT, 0.0f);
const float NOT_A_NUMBER = std::numeric_limits<float>::quiet_NaN();

} // namespace

void setUp() {}
void tearDown() {}

void test_the_limit_is_170_degrees() { TEST_ASSERT_TRUE(MAX_SAFE_TEMP == 170.0); }

void test_a_new_latch_is_not_tripped() {
    OverTemperatureLatch latch;
    TEST_ASSERT_FALSE(latch.isTripped());
}

void test_temperatures_at_or_below_the_limit_do_not_trip() {
    OverTemperatureLatch latch;
    for (float temperature : {0.0f, 25.0f, 93.0f, 150.0f, 169.9f, JUST_BELOW, LIMIT}) {
        TEST_ASSERT_FALSE(latch.observe(temperature));
        TEST_ASSERT_FALSE(latch.isTripped());
    }
}

void test_a_temperature_above_the_limit_trips() {
    for (float temperature : {JUST_ABOVE, 170.1f, 171.0f, 500.0f, std::numeric_limits<float>::infinity()}) {
        OverTemperatureLatch latch;
        TEST_ASSERT_TRUE(latch.observe(temperature));
        TEST_ASSERT_TRUE(latch.isTripped());
    }
}

void test_once_tripped_it_stays_tripped() {
    OverTemperatureLatch latch;
    latch.observe(170.5f);
    for (float temperature : {LIMIT, 169.0f, 93.0f, 20.0f, 0.0f, -10.0f, NOT_A_NUMBER, 200.0f}) {
        TEST_ASSERT_TRUE(latch.observe(temperature));
        TEST_ASSERT_TRUE(latch.isTripped());
    }
}

// The thermocouple loop never feeds the latch a failed read (it reports those as 0 and leaves the filtered
// temperature alone), but zero and negative temperatures must not trip it either.
void test_zero_and_negative_temperatures_do_not_trip() {
    OverTemperatureLatch latch;
    for (float temperature : {0.0f, -0.1f, -250.0f, -std::numeric_limits<float>::infinity()}) {
        TEST_ASSERT_FALSE(latch.observe(temperature));
    }
}

// As before the latch was split out: `NaN > MAX_SAFE_TEMP` is false, so NaN does not trip.
void test_nan_does_not_trip() {
    OverTemperatureLatch latch;
    TEST_ASSERT_FALSE(latch.observe(NOT_A_NUMBER));
    TEST_ASSERT_FALSE(latch.isTripped());
}

void test_it_trips_on_the_first_temperature_above_the_limit_in_a_rising_series() {
    OverTemperatureLatch latch;
    TEST_ASSERT_FALSE(latch.observe(168.0f));
    TEST_ASSERT_FALSE(latch.observe(169.5f));
    TEST_ASSERT_FALSE(latch.observe(LIMIT));
    TEST_ASSERT_TRUE(latch.observe(170.4f));
    TEST_ASSERT_TRUE(latch.observe(165.0f));
}

void test_there_is_no_peak_before_a_trip() {
    OverTemperatureLatch latch;
    for (float temperature : {25.0f, 150.0f, LIMIT}) {
        latch.observe(temperature);
        TEST_ASSERT_EQUAL_FLOAT(0.0f, latch.peakSinceTrip());
    }
}

void test_the_peak_starts_at_the_temperature_that_tripped() {
    OverTemperatureLatch latch;
    latch.observe(169.0f);
    latch.observe(170.1f);
    TEST_ASSERT_EQUAL_FLOAT(170.1f, latch.peakSinceTrip());
}

void test_the_peak_follows_a_rise_and_holds_through_a_fall() {
    OverTemperatureLatch latch;
    for (float temperature : {170.1f, 173.0f, 176.0f})
        latch.observe(temperature);
    TEST_ASSERT_EQUAL_FLOAT(176.0f, latch.peakSinceTrip());
    for (float temperature : {175.0f, 150.0f, 20.0f, 0.0f, NOT_A_NUMBER, 175.9f})
        latch.observe(temperature);
    TEST_ASSERT_EQUAL_FLOAT(176.0f, latch.peakSinceTrip());
    latch.observe(181.5f);
    TEST_ASSERT_EQUAL_FLOAT(181.5f, latch.peakSinceTrip());
}

// A trip with no temperature behind it holds like any other and records no peak until a temperature is observed.
void test_a_trip_without_a_temperature_holds_and_has_no_peak() {
    OverTemperatureLatch latch;
    latch.trip();
    TEST_ASSERT_TRUE(latch.isTripped());
    TEST_ASSERT_EQUAL_FLOAT(0.0f, latch.peakSinceTrip());
    TEST_ASSERT_TRUE(latch.observe(120.0f));
    TEST_ASSERT_EQUAL_FLOAT(120.0f, latch.peakSinceTrip());
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_the_limit_is_170_degrees);
    RUN_TEST(test_a_new_latch_is_not_tripped);
    RUN_TEST(test_temperatures_at_or_below_the_limit_do_not_trip);
    RUN_TEST(test_a_temperature_above_the_limit_trips);
    RUN_TEST(test_once_tripped_it_stays_tripped);
    RUN_TEST(test_zero_and_negative_temperatures_do_not_trip);
    RUN_TEST(test_nan_does_not_trip);
    RUN_TEST(test_it_trips_on_the_first_temperature_above_the_limit_in_a_rising_series);
    RUN_TEST(test_there_is_no_peak_before_a_trip);
    RUN_TEST(test_the_peak_starts_at_the_temperature_that_tripped);
    RUN_TEST(test_the_peak_follows_a_rise_and_holds_through_a_fall);
    RUN_TEST(test_a_trip_without_a_temperature_holds_and_has_no_peak);
    return UNITY_END();
}
