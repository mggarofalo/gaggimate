// Unit tests: whether the display takes the boiler as heating, and what it does with a request to start a PID
// autotune (openspec/specs/autotune-start-check).
// Host-side, no ESP32/Arduino runtime — pio test -e native -f test_autotune_start.

#include <unity.h>

#include <cmath>
#include <cstring>
#include <functional>

#include "display/core/AutotuneStart.h"

using autotune_start::decide;
using autotune_start::StartResult;
using autotune_start::Tracker;
using autotune_start::Verdict;
using boiler_report::Report;

void setUp() {}
void tearDown() {}

// A verified report as the controller sends them, four a second.
static Report report(uint32_t ms, float temperature, float heaterOn = 0.0f) {
    Report r;
    r.ms = ms;
    r.temperature = temperature;
    r.hasDiagnostics = true;
    r.diagnostics.rawTemperature = temperature + 8.0f;
    r.diagnostics.heaterOnFraction = heaterOn;
    return r;
}

// Feeds a report every 250 ms from `fromMs` up to and including `toMs`.
static void feed(Tracker &tracker, uint32_t fromMs, uint32_t toMs, const std::function<float(uint32_t)> &temperatureAt,
                 float heaterOn = 0.0f) {
    for (uint32_t elapsed = 0; elapsed <= toMs - fromMs; elapsed += 250)
        tracker.add(report(fromMs + elapsed, temperatureAt(fromMs + elapsed), heaterOn));
}

static float cold(uint32_t) { return 23.5f; }

void test_no_reports_is_unknown() {
    Tracker tracker;
    TEST_ASSERT_EQUAL(Verdict::Unknown, tracker.verdict(0));
    TEST_ASSERT_EQUAL(Verdict::Unknown, tracker.verdict(60000));
}

void test_cold_and_at_rest_is_steady() {
    Tracker tracker;
    feed(tracker, 0, 30000, cold);
    TEST_ASSERT_EQUAL(Verdict::Steady, tracker.verdict(30000));
}

// Steady says nothing about how hot: the 50 °C limit is the web UI's advice and refuses nothing.
void test_hot_and_at_rest_is_steady() {
    Tracker tracker;
    feed(tracker, 0, 40000, [](uint32_t) { return 93.0f; });
    TEST_ASSERT_EQUAL(Verdict::Steady, tracker.verdict(40000));
}

void test_sensor_noise_is_not_a_rise() {
    Tracker tracker;
    feed(tracker, 0, 30000, [](uint32_t ms) { return 23.5f + ((ms / 250) % 2 ? 0.25f : -0.25f); });
    TEST_ASSERT_EQUAL(Verdict::Steady, tracker.verdict(30000));
}

void test_the_heater_on_is_heating_at_once() {
    Tracker tracker;
    tracker.add(report(1000, 23.5f, 0.4f));
    TEST_ASSERT_EQUAL(Verdict::Heating, tracker.verdict(1000));
}

// Heat put in during the dead time has not reached the sensor: the reading is flat and the boiler is still heating.
void test_heating_for_30_s_after_the_heater_went_off() {
    Tracker tracker;
    feed(tracker, 0, 20000, cold);
    const uint32_t on = 20250;
    tracker.add(report(on, 23.5f, 0.1f)); // one report with the heater on
    TEST_ASSERT_EQUAL(Verdict::Heating, tracker.verdict(on));
    feed(tracker, on + 250, 30000, cold);
    TEST_ASSERT_EQUAL(Verdict::Heating, tracker.verdict(30000));
    feed(tracker, 30250, on + autotune_start::HEATER_OFF_MS, cold);
    TEST_ASSERT_EQUAL(Verdict::Heating, tracker.verdict(on + autotune_start::HEATER_OFF_MS));
    TEST_ASSERT_EQUAL(Verdict::Steady, tracker.verdict(on + autotune_start::HEATER_OFF_MS + 1));
    feed(tracker, on + autotune_start::HEATER_OFF_MS + 250, 60000, cold);
    TEST_ASSERT_EQUAL(Verdict::Steady, tracker.verdict(60000));
}

// The heater holds brew temperature with short pulses: heating, however steady the reading.
void test_holding_a_temperature_is_heating() {
    Tracker tracker;
    for (uint32_t ms = 0; ms <= 60000; ms += 250)
        tracker.add(report(ms, 93.0f, ms % 5000 == 0 ? 0.25f : 0.0f));
    TEST_ASSERT_EQUAL(Verdict::Heating, tracker.verdict(60000));
}

// The heater has been off for longer than 30 s but its heat is still arriving.
void test_a_rise_with_the_heater_off_is_heating() {
    Tracker tracker;
    feed(tracker, 0, 40000, [](uint32_t ms) { return 30.0f + 0.2f * (ms / 1000.0f); }); // 38 °C at 40 s, 36 °C at 30 s
    TEST_ASSERT_EQUAL(Verdict::Heating, tracker.verdict(40000));
}

void test_a_rise_of_exactly_1_degree_in_10_s_is_steady_and_a_little_more_is_heating() {
    Tracker exact;
    exact.add(report(0, 30.0f));
    exact.add(report(10000, 31.0f));
    TEST_ASSERT_EQUAL(Verdict::Steady, exact.verdict(10000));
    Tracker more;
    more.add(report(0, 30.0f));
    more.add(report(10000, 31.1f));
    TEST_ASSERT_EQUAL(Verdict::Heating, more.verdict(10000));
}

void test_hot_and_rising_is_heating() {
    Tracker tracker;
    feed(tracker, 0, 40000, [](uint32_t ms) { return 40.0f + ms / 1000.0f; }); // 80 °C at 40 s
    TEST_ASSERT_EQUAL(Verdict::Heating, tracker.verdict(40000));
}

void test_cooling_down_is_steady() {
    Tracker tracker;
    feed(tracker, 0, 40000, [](uint32_t ms) { return 49.0f - 0.1f * (ms / 1000.0f); });
    TEST_ASSERT_EQUAL(Verdict::Steady, tracker.verdict(40000));
}

// With the heater off the trend needs a reading 10 to 20 s old; until there is one the display cannot tell.
void test_unknown_until_10_s_of_reports() {
    Tracker tracker;
    feed(tracker, 5000, 9000, cold);
    TEST_ASSERT_EQUAL(Verdict::Unknown, tracker.verdict(9000));
    feed(tracker, 9250, 14750, cold);
    TEST_ASSERT_EQUAL(Verdict::Unknown, tracker.verdict(14750));
    tracker.add(report(15000, 23.5f));
    TEST_ASSERT_EQUAL(Verdict::Steady, tracker.verdict(15000));
}

void test_unknown_when_the_reports_stop() {
    Tracker tracker;
    feed(tracker, 0, 30000, cold);
    TEST_ASSERT_EQUAL(Verdict::Steady, tracker.verdict(30000 + autotune_start::MAX_REPORT_AGE_MS));
    TEST_ASSERT_EQUAL(Verdict::Unknown, tracker.verdict(30000 + autotune_start::MAX_REPORT_AGE_MS + 1));
}

// Heating reports that stopped 4 s ago say nothing about now.
void test_unknown_when_the_reports_stop_while_heating() {
    Tracker tracker;
    feed(tracker, 0, 30000, cold, 1.0f);
    TEST_ASSERT_EQUAL(Verdict::Heating, tracker.verdict(30000));
    TEST_ASSERT_EQUAL(Verdict::Unknown, tracker.verdict(34000));
}

void test_a_gap_in_the_reports_is_unknown_until_10_s_have_arrived_again() {
    Tracker tracker;
    feed(tracker, 0, 30000, cold);
    feed(tracker, 60000, 65000, cold); // nothing for 30 s, then 5 s of reports
    TEST_ASSERT_EQUAL(Verdict::Unknown, tracker.verdict(65000));
    feed(tracker, 65250, 70000, cold);
    TEST_ASSERT_EQUAL(Verdict::Steady, tracker.verdict(70000));
}

static void assertUnverified(const std::function<void(Report &)> &spoil, const char *what) {
    Report r = report(0, 23.5f);
    spoil(r);
    TEST_ASSERT_FALSE_MESSAGE(autotune_start::verified(r), what);
}

void test_which_reports_are_verified() {
    TEST_ASSERT_TRUE(autotune_start::verified(report(0, 23.5f)));
    TEST_ASSERT_TRUE(autotune_start::verified(report(0, 23.5f, 1.0f)));
    assertUnverified([](Report &r) { r.hasDiagnostics = false; }, "no diagnostics (stock controller)");
    assertUnverified([](Report &r) { r.diagnostics.faults = 1; }, "failed reads");
    assertUnverified([](Report &r) { r.diagnostics.faults = 2; }, "sensor in error");
    assertUnverified([](Report &r) { r.diagnostics.faults = 4; }, "over-temperature tripped");
    assertUnverified([](Report &r) { r.diagnostics.tripReason = 3; }, "a held trip reason with no fault flag");
    assertUnverified([](Report &r) { r.diagnostics.rawTemperature = 0.0f; }, "the last read failed");
    assertUnverified([](Report &r) { r.temperature = NAN; }, "a temperature that is no number");
}

// A controller that sends no diagnostics: the display can never tell, so it never refuses.
void test_reports_without_diagnostics_are_unknown() {
    Tracker tracker;
    for (uint32_t ms = 0; ms <= 30000; ms += 250) {
        Report r = report(ms, 30.0f + ms / 1000.0f, 1.0f);
        r.hasDiagnostics = false;
        tracker.add(r);
    }
    TEST_ASSERT_EQUAL(Verdict::Unknown, tracker.verdict(30000));
}

void test_one_unverified_report_changes_nothing() {
    Tracker tracker;
    feed(tracker, 0, 30000, cold);
    Report faulty = report(30250, -8.0f);
    faulty.diagnostics.faults = 2;
    faulty.diagnostics.rawTemperature = 0.0f;
    tracker.add(faulty);
    TEST_ASSERT_EQUAL(Verdict::Steady, tracker.verdict(30250));
    feed(tracker, 30500, 45000, cold);
    TEST_ASSERT_EQUAL(Verdict::Steady, tracker.verdict(45000)); // the faulty reading is not in the history
}

void test_unverified_reports_for_3_s_are_unknown() {
    Tracker tracker;
    feed(tracker, 0, 30000, cold);
    for (uint32_t ms = 30250; ms <= 34000; ms += 250) {
        Report tripped = report(ms, 23.5f);
        tripped.diagnostics.tripReason = 3;
        tracker.add(tripped);
    }
    TEST_ASSERT_EQUAL(Verdict::Unknown, tracker.verdict(34000));
}

// millis() wraps after 49.7 days; ages that straddle the wrap are still right.
void test_across_the_millis_wrap() {
    Tracker tracker;
    const uint32_t start = UINT32_MAX - 14999; // 15 s before the wrap
    feed(tracker, start, start + 30000, cold);
    TEST_ASSERT_EQUAL(Verdict::Steady, tracker.verdict(start + 30000));

    Tracker heated;
    heated.add(report(start, 23.5f, 1.0f));
    feed(heated, start + 250, start + 30000, cold);
    TEST_ASSERT_EQUAL(Verdict::Heating, heated.verdict(start + 30000));
    feed(heated, start + 30250, start + 40000, cold);
    TEST_ASSERT_EQUAL(Verdict::Steady, heated.verdict(start + 40000));
}

// A heater that was on once is not "on in the last 30 s" again when millis() comes round to the same value.
void test_an_old_heater_report_does_not_return_with_the_wrap() {
    Tracker tracker;
    tracker.add(report(1000, 23.5f, 1.0f));
    feed(tracker, 1250, 60000, cold);
    // 49.7 days later, at the same millis() as the heater report
    const uint32_t later = 1000;
    feed(tracker, later - 20000, later, cold);
    TEST_ASSERT_EQUAL(Verdict::Steady, tracker.verdict(later));
}

// The caller read the clock, then a report arrived before the tracker was asked.
void test_a_report_just_after_the_callers_clock() {
    Tracker steady;
    feed(steady, 0, 30000, cold);
    TEST_ASSERT_EQUAL(Verdict::Steady, steady.verdict(29999));
    Tracker heating;
    feed(heating, 0, 30000, cold, 1.0f);
    TEST_ASSERT_EQUAL(Verdict::Heating, heating.verdict(29999));
}

void test_only_heating_refuses() {
    TEST_ASSERT_EQUAL(StartResult::Started, decide(false, Verdict::Steady));
    TEST_ASSERT_EQUAL(StartResult::Started, decide(false, Verdict::Unknown));
    TEST_ASSERT_EQUAL(StartResult::Heating, decide(false, Verdict::Heating));
}

void test_busy_comes_first() {
    TEST_ASSERT_EQUAL(StartResult::Busy, decide(true, Verdict::Steady));
    TEST_ASSERT_EQUAL(StartResult::Busy, decide(true, Verdict::Unknown));
    TEST_ASSERT_EQUAL(StartResult::Busy, decide(true, Verdict::Heating));
}

// The words the web UI reads.
void test_names_and_reasons() {
    TEST_ASSERT_EQUAL_STRING("unknown", autotune_start::name(Verdict::Unknown));
    TEST_ASSERT_EQUAL_STRING("steady", autotune_start::name(Verdict::Steady));
    TEST_ASSERT_EQUAL_STRING("heating", autotune_start::name(Verdict::Heating));
    TEST_ASSERT_NULL(autotune_start::reason(StartResult::Started));
    TEST_ASSERT_EQUAL_STRING("busy", autotune_start::reason(StartResult::Busy));
    TEST_ASSERT_EQUAL_STRING("heating", autotune_start::reason(StartResult::Heating));
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_no_reports_is_unknown);
    RUN_TEST(test_cold_and_at_rest_is_steady);
    RUN_TEST(test_hot_and_at_rest_is_steady);
    RUN_TEST(test_sensor_noise_is_not_a_rise);
    RUN_TEST(test_the_heater_on_is_heating_at_once);
    RUN_TEST(test_heating_for_30_s_after_the_heater_went_off);
    RUN_TEST(test_holding_a_temperature_is_heating);
    RUN_TEST(test_a_rise_with_the_heater_off_is_heating);
    RUN_TEST(test_a_rise_of_exactly_1_degree_in_10_s_is_steady_and_a_little_more_is_heating);
    RUN_TEST(test_hot_and_rising_is_heating);
    RUN_TEST(test_cooling_down_is_steady);
    RUN_TEST(test_unknown_until_10_s_of_reports);
    RUN_TEST(test_unknown_when_the_reports_stop);
    RUN_TEST(test_unknown_when_the_reports_stop_while_heating);
    RUN_TEST(test_a_gap_in_the_reports_is_unknown_until_10_s_have_arrived_again);
    RUN_TEST(test_which_reports_are_verified);
    RUN_TEST(test_reports_without_diagnostics_are_unknown);
    RUN_TEST(test_one_unverified_report_changes_nothing);
    RUN_TEST(test_unverified_reports_for_3_s_are_unknown);
    RUN_TEST(test_across_the_millis_wrap);
    RUN_TEST(test_an_old_heater_report_does_not_return_with_the_wrap);
    RUN_TEST(test_a_report_just_after_the_callers_clock);
    RUN_TEST(test_only_heating_refuses);
    RUN_TEST(test_busy_comes_first);
    RUN_TEST(test_names_and_reasons);
    return UNITY_END();
}
