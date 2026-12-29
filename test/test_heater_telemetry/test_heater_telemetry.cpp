// Unit tests: the heater's measured on-time and on-fraction, and the power it publishes.
// Host-side, no ESP32/Arduino runtime — pio test -e native -f test_heater_telemetry.

#include <unity.h>

#include <cstdint>
#include <initializer_list>

#include "peripherals/HeaterTelemetry.h"

namespace {

constexpr uint32_t T0 = 100000;
constexpr uint32_t REPORT_MS = 250;
constexpr uint32_t PWM_WINDOW_MS = 1000;

// Drive the pin as the heater's software pulse-width modulation does (on for the first `onMs` of each second,
// written every 10 ms) and report every 250 ms. Returns the last fraction reported.
float runPwm(HeaterOutputMeter &meter, TrailingOnFraction &fraction, uint32_t &now, uint32_t onMs, uint32_t durationMs) {
    float last = 0.0f;
    for (const uint32_t end = now + durationMs; now != end;) {
        meter.record((now - T0) % PWM_WINDOW_MS < onMs, now);
        now += 10;
        if ((now - T0) % REPORT_MS == 0)
            last = fraction.sample(now, meter.onTimeMs(now));
    }
    return last;
}

} // namespace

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

void test_a_pin_never_written_has_no_on_time() {
    HeaterOutputMeter meter;
    TEST_ASSERT_EQUAL_UINT32(0, meter.onTimeMs(T0));
    TEST_ASSERT_EQUAL_UINT32(0, meter.onTimeMs(T0 + 60000));
}

void test_on_time_is_the_time_between_an_on_write_and_the_next_off_write() {
    HeaterOutputMeter meter;
    meter.record(false, T0);
    meter.record(true, T0 + 100);
    TEST_ASSERT_EQUAL_UINT32(50, meter.onTimeMs(T0 + 150));
    meter.record(false, T0 + 400);
    TEST_ASSERT_EQUAL_UINT32(300, meter.onTimeMs(T0 + 400));
    TEST_ASSERT_EQUAL_UINT32(300, meter.onTimeMs(T0 + 5000));
}

void test_repeated_writes_of_the_same_state_count_once() {
    HeaterOutputMeter meter;
    for (uint32_t t = 0; t < 1000; t += 10)
        meter.record(true, T0 + t);
    meter.record(false, T0 + 1000);
    for (uint32_t t = 1000; t < 2000; t += 10)
        meter.record(false, T0 + t);
    TEST_ASSERT_EQUAL_UINT32(1000, meter.onTimeMs(T0 + 2000));
}

// Another task can arrive with a time read before the meter's latest write. Nothing is counted twice or lost.
void test_a_time_older_than_the_last_write_is_ignored() {
    HeaterOutputMeter meter;
    meter.record(true, T0);
    meter.record(true, T0 + 100);
    TEST_ASSERT_EQUAL_UINT32(100, meter.onTimeMs(T0 + 90));
    meter.record(false, T0 + 95); // a stop() that read the clock early: the pin is off from the meter's latest time
    TEST_ASSERT_EQUAL_UINT32(100, meter.onTimeMs(T0 + 300));
}

void test_on_time_survives_the_clock_wrapping() {
    HeaterOutputMeter meter;
    const uint32_t beforeWrap = UINT32_MAX - 99;
    meter.record(false, beforeWrap - 10);
    meter.record(true, beforeWrap);
    TEST_ASSERT_EQUAL_UINT32(300, meter.onTimeMs(beforeWrap + 300)); // 200 ms past the wrap
}

void test_the_first_report_has_no_fraction() {
    TrailingOnFraction fraction;
    TEST_ASSERT_EQUAL_FLOAT(0.0f, fraction.sample(T0, 12345));
}

void test_a_heater_that_is_off_reports_zero() {
    HeaterOutputMeter meter;
    TrailingOnFraction fraction;
    uint32_t now = T0;
    TEST_ASSERT_EQUAL_FLOAT(0.0f, runPwm(meter, fraction, now, 0, 5000));
}

void test_a_pin_held_on_reports_one() {
    HeaterOutputMeter meter;
    TrailingOnFraction fraction;
    uint32_t now = T0;
    TEST_ASSERT_EQUAL_FLOAT(1.0f, runPwm(meter, fraction, now, PWM_WINDOW_MS, 5000));
}

// Each report covers one whole pulse-width window, so every report reads the duty, whatever its phase.
void test_every_report_reads_the_duty() {
    for (uint32_t onMs : {100u, 300u, 500u, 770u}) {
        HeaterOutputMeter meter;
        TrailingOnFraction fraction;
        uint32_t now = T0;
        runPwm(meter, fraction, now, onMs, 2000);
        for (int report = 0; report < 12; report++)
            TEST_ASSERT_FLOAT_WITHIN(0.011f, static_cast<float>(onMs) / 1000.0f, runPwm(meter, fraction, now, onMs, REPORT_MS));
    }
}

void test_the_fraction_covers_the_last_four_reports_only() {
    HeaterOutputMeter meter;
    TrailingOnFraction fraction;
    uint32_t now = T0;
    runPwm(meter, fraction, now, PWM_WINDOW_MS, 3000); // full power
    TEST_ASSERT_FLOAT_WITHIN(0.011f, 0.75f, runPwm(meter, fraction, now, 0, 250));
    TEST_ASSERT_FLOAT_WITHIN(0.011f, 0.50f, runPwm(meter, fraction, now, 0, 250));
    TEST_ASSERT_FLOAT_WITHIN(0.011f, 0.25f, runPwm(meter, fraction, now, 0, 250));
    TEST_ASSERT_EQUAL_FLOAT(0.0f, runPwm(meter, fraction, now, 0, 250));
}

void test_early_reports_cover_the_reports_there_are() {
    TrailingOnFraction fraction;
    fraction.sample(T0, 0);
    TEST_ASSERT_EQUAL_FLOAT(1.0f, fraction.sample(T0 + 250, 250));
    TEST_ASSERT_EQUAL_FLOAT(0.5f, fraction.sample(T0 + 500, 250));
}

void test_two_reports_at_the_same_time_do_not_divide_by_zero() {
    TrailingOnFraction fraction;
    fraction.sample(T0, 0);
    TEST_ASSERT_EQUAL_FLOAT(0.0f, fraction.sample(T0, 0));
}

void test_the_fraction_never_exceeds_one() {
    TrailingOnFraction fraction;
    fraction.sample(T0, 0);
    TEST_ASSERT_EQUAL_FLOAT(1.0f, fraction.sample(T0 + 250, 260));
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_power_is_zero_when_not_regulating);
    RUN_TEST(test_power_is_the_control_output_when_regulating);
    RUN_TEST(test_a_pin_never_written_has_no_on_time);
    RUN_TEST(test_on_time_is_the_time_between_an_on_write_and_the_next_off_write);
    RUN_TEST(test_repeated_writes_of_the_same_state_count_once);
    RUN_TEST(test_a_time_older_than_the_last_write_is_ignored);
    RUN_TEST(test_on_time_survives_the_clock_wrapping);
    RUN_TEST(test_the_first_report_has_no_fraction);
    RUN_TEST(test_a_heater_that_is_off_reports_zero);
    RUN_TEST(test_a_pin_held_on_reports_one);
    RUN_TEST(test_every_report_reads_the_duty);
    RUN_TEST(test_the_fraction_covers_the_last_four_reports_only);
    RUN_TEST(test_early_reports_cover_the_reports_there_are);
    RUN_TEST(test_two_reports_at_the_same_time_do_not_divide_by_zero);
    RUN_TEST(test_the_fraction_never_exceeds_one);
    return UNITY_END();
}
