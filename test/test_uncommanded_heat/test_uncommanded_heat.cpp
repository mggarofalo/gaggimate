// Unit tests: whether the boiler is heating although the heater is commanded off, the alarm that latches on it, and
// the words the display shows for a boiler fault (openspec/specs/uncommanded-heat).
// Host-side, no ESP32/Arduino runtime — pio test -e native -f test_uncommanded_heat.
//
// The detector is replayed against the machine's own telemetry (data/README.md) and against synthetic boilers for
// what was never recorded. Where a test states a margin it is the unexplained rise in °C, against MIN_EXCESS (8).

#include <unity.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <limits>
#include <string>
#include <vector>

#include "display/core/BoilerFault.h"
#include "display/core/UncommandedHeat.h"
#include "replay.h"

using boiler_report::Report;
using uncommanded_heat::Ack;
using uncommanded_heat::Detector;
using uncommanded_heat::Evidence;
using uncommanded_heat::Monitor;
using uncommanded_heat::Status;

void setUp() {}
void tearDown() {}

// ---------------------------------------------------------------------------------------------------------------
// Helpers

static constexpr float NONE = -1000.0f; // "no evidence at all" for a largest excess

// A report as the fork's controller sends them.
static Report report(uint32_t ms, float raw, float heaterOn = 0.0f, uint8_t faults = 0) {
    Report r;
    r.ms = ms;
    r.temperature = raw - 8.0f;
    r.hasDiagnostics = true;
    r.diagnostics.rawTemperature = raw;
    r.diagnostics.heaterOnFraction = heaterOn;
    r.diagnostics.faults = faults;
    return r;
}

// What a replay found.
struct Found {
    bool heating = false;        // the rule found uncommanded heat at some point
    uint32_t firstMs = 0;        // when it first did
    float largest = NONE;        // the largest unexplained rise, ramp or not
    float largestBefore = NONE;  // the same, before `beforeMs`
    float largestHeating = NONE; // the largest while the rule held
};

static Found replayed(const std::vector<Report> &reports, uint32_t beforeMs = 0) {
    Found found;
    Detector detector;
    for (const Report &r : reports) {
        if (!detector.add(r))
            continue;
        const Evidence e = detector.evidence();
        float excess;
        if (e.excess(&excess)) {
            found.largest = std::max(found.largest, excess);
            if (static_cast<int32_t>(r.ms - beforeMs) < 0)
                found.largestBefore = std::max(found.largestBefore, excess);
            if (e.heating())
                found.largestHeating = std::max(found.largestHeating, excess);
        }
        if (e.heating() && !found.heating) {
            found.heating = true;
            found.firstMs = r.ms;
        }
    }
    return found;
}

// A synthetic boiler: `rate` reports a second from `fromMs` for `seconds`, with the raw temperature and the commanded
// on-fraction given by the second (and its fraction) since the start.
static std::vector<Report> boiler(uint32_t fromMs, float seconds, const std::function<float(float)> &raw,
                                  const std::function<float(float)> &heaterOn, int rate = 4) {
    std::vector<Report> reports;
    const int count = static_cast<int>(seconds * static_cast<float>(rate));
    for (int i = 0; i < count; i++) {
        const float t = static_cast<float>(i) / static_cast<float>(rate);
        reports.push_back(report(fromMs + static_cast<uint32_t>(i) * 1000u / static_cast<uint32_t>(rate), raw(t), heaterOn(t)));
    }
    return reports;
}

static float off(float) { return 0.0f; }

// At rest at `base` for `restS`, then climbing at `perSecond`.
static std::function<float(float)> ramp(float base, float restS, float perSecond) {
    return [=](float t) { return t < restS ? base : base + (t - restS) * perSecond; };
}

static float secondsAfter(uint32_t ms, uint32_t startMs, float restS) {
    return static_cast<float>(ms - startMs) / 1000.0f - restS;
}

// ---------------------------------------------------------------------------------------------------------------
// The event of 2027-01-01

void test_record_10_is_found_a_few_seconds_after_the_trip_and_not_before() {
    const replay::Run run = replay::flightRecord("flight-record-10.csv");
    const Found found = replayed(run.reports, run.tripMs);
    TEST_ASSERT_TRUE(found.heating);
    const float afterTrip = static_cast<float>(static_cast<int32_t>(found.firstMs - run.tripMs)) / 1000.0f;
    // The command reached 0 only 27 s before the trip, and until then the climb is no more than a coast would be.
    TEST_ASSERT_FLOAT_WITHIN(1.5f, 7.6f, afterTrip);
    // Before the trip the rule is 6.7 °C short of a finding: nothing like a near miss leads up to it.
    TEST_ASSERT_TRUE(found.largestBefore < 2.0f);
}

void test_record_10_first_rise_and_second_rise_both_pass_the_threshold_with_room() {
    const replay::Run run = replay::flightRecord("flight-record-10.csv");
    std::vector<Report> first, second;
    for (const Report &r : run.reports)
        (static_cast<int32_t>(r.ms - run.tripMs) < 40000 ? first : second).push_back(r);
    // The first rise, through the trip: 1.4 times the threshold at its peak.
    TEST_ASSERT_TRUE(replayed(first).largestHeating >= 11.0f);
    // The second, 42 to 83 s after the trip, with the controller latched off throughout: found without the first.
    const Found again = replayed(run.reports);
    TEST_ASSERT_TRUE(again.largestHeating >= 13.0f);
}

void test_record_10_seen_from_ten_seconds_before_the_trip_is_found_on_the_second_rise() {
    // A display that restarts in the middle of the event has no history: it finds the second climb.
    const replay::Run run = replay::flightRecord("flight-record-10.csv");
    std::vector<Report> late;
    for (const Report &r : run.reports)
        if (static_cast<int32_t>(r.ms - run.tripMs) >= -10000)
            late.push_back(r);
    const Found found = replayed(late);
    TEST_ASSERT_TRUE(found.heating);
    const float afterTrip = static_cast<float>(static_cast<int32_t>(found.firstMs - run.tripMs)) / 1000.0f;
    TEST_ASSERT_TRUE(afterTrip > 60.0f && afterTrip < 85.0f);
}

void test_the_same_event_at_one_sample_a_second_is_found_in_the_same_seconds() {
    const replay::Run run = replay::history("fault-1-hz.csv", 0);
    const Found found = replayed(run.reports, 217000);
    TEST_ASSERT_TRUE(found.heating);
    TEST_ASSERT_TRUE(found.firstMs >= 220000 && found.firstMs <= 227000); // 3 to 10 s after the trip at t_s 217
    TEST_ASSERT_TRUE(found.largestBefore < 2.0f);
}

// ---------------------------------------------------------------------------------------------------------------
// Normal use: never found, and never near

static void assertNormal(const char *name, float atMost) {
    const replay::Run run = replay::history(name);
    const Found found = replayed(run.reports);
    TEST_ASSERT_FALSE_MESSAGE(found.heating, name);
    TEST_ASSERT_TRUE_MESSAGE(found.largest > NONE, name); // the episode was judged, not skipped
    char message[96];
    snprintf(message, sizeof(message), "%s: largest unexplained rise %.2f", name, static_cast<double>(found.largest));
    TEST_ASSERT_TRUE_MESSAGE(found.largest <= atMost, message);
}

void test_a_warm_up_to_brew_temperature_is_not_found() { assertNormal("brew-warm-up.csv", 0.0f); }
void test_a_steam_heat_up_from_the_touch_screen_is_not_found() { assertNormal("steam-heat-up.csv", 2.0f); }
void test_the_coast_after_full_power_is_cut_is_not_found() { assertNormal("cut-after-12-s.csv", 0.0f); }
void test_the_coast_after_24_s_of_steam_is_not_found() { assertNormal("steam-24-s-then-brew.csv", 0.0f); }
void test_a_thermocouple_being_handled_is_not_found() { assertNormal("thermocouple-handling.csv", 3.0f); }
void test_three_shots_are_not_found() { assertNormal("three-shots.csv", 2.0f); }
void test_brew_temperature_held_is_not_found() { assertNormal("brew-held-20-min.csv", 2.0f); }
// The nearest the normal data come: 2.75 °C, a third of the threshold, and not a ramp. Its steps are of 1.5 °C, less
// than a heater makes in a second, so nothing is taken off for them.
void test_the_sensor_stepping_in_standby_is_not_found() { assertNormal("standby-sensor-steps.csv", 3.0f); }

// ---------------------------------------------------------------------------------------------------------------
// Synthetic boilers: what was never recorded

void test_the_heater_on_in_standby_is_found_within_twenty_seconds() {
    // Cold and off for two minutes, then 1 °C/s, the rate of the 2027-01-01 event, with nothing commanded.
    const Found found = replayed(boiler(1000000, 180, ramp(25, 120, 1.0f), off));
    TEST_ASSERT_TRUE(found.heating);
    const float after = secondsAfter(found.firstMs, 1000000, 120);
    TEST_ASSERT_TRUE(after >= 10.0f && after <= 20.0f);
}

void test_the_heater_on_while_holding_brew_temperature_is_found_within_twenty_five_seconds() {
    // Holding 101 °C raw on 8 % duty. The switch is flipped: the boiler climbs at 1 °C/s and the regulator gives up
    // within 4 s. The trickle before it is paid for, which costs a few seconds.
    const auto duty = [](float t) { return t < 124 ? 0.08f : 0.0f; };
    const Found found = replayed(boiler(1000000, 180, ramp(101, 120, 1.0f), duty));
    TEST_ASSERT_TRUE(found.heating);
    const float after = secondsAfter(found.firstMs, 1000000, 120);
    TEST_ASSERT_TRUE(after >= 10.0f && after <= 25.0f);
}

void test_a_boiler_that_was_cooling_is_found_later() {
    // A rise is measured from the hottest reading of the last 90 s, so a boiler that was cooling first has to pass
    // where it was. The machine cools by 0.2 °C/s from brew temperature and 0.4 °C/s from 190 °C.
    const float cooling[] = {0.2f, 0.4f};
    const float within[] = {30.0f, 40.0f};
    for (int i = 0; i < 2; i++) {
        const float rate = cooling[i];
        const auto raw = [=](float t) { return t < 150 ? 150.0f - rate * t : 150.0f - rate * 150.0f + (t - 150); };
        const Found found = replayed(boiler(1000000, 260, raw, off));
        TEST_ASSERT_TRUE(found.heating);
        const float after = secondsAfter(found.firstMs, 1000000, 150);
        TEST_ASSERT_TRUE(after > 20.0f && after <= within[i]);
    }
}

void test_a_heater_at_part_power_is_found_by_the_long_lag() {
    // A relay half shorted heats at about half power. The short lag never reaches 8 °C at these rates.
    const float rates[] = {0.35f, 0.45f, 0.6f};
    for (const float rate : rates) {
        const Found found = replayed(boiler(1000000, 220, ramp(25, 120, rate), off));
        TEST_ASSERT_TRUE(found.heating);
        TEST_ASSERT_TRUE(secondsAfter(found.firstMs, 1000000, 120) <= 40.0f);
    }
}

void test_a_slow_drift_is_not_found() {
    // 0.1 °C/s is 6 °C a minute: a boiler warming from a hot group or the sun, not a heater.
    TEST_ASSERT_FALSE(replayed(boiler(1000000, 400, ramp(25, 120, 0.1f), off)).heating);
}

void test_full_power_from_cold_and_its_coast_are_not_found() {
    // 60 s at full power, 1.2 °C/s after a dead time of 8 s, then cut: the reading climbs another 19 °C over the
    // next 20 s, a little more than the most the machine has shown (15.5 °C, 2026-12-31 20:20).
    const auto raw = [](float t) {
        if (t < 128)
            return 25.0f;
        if (t < 188)
            return 25.0f + (t - 128) * 1.2f;
        if (t < 200)
            return 97.0f + (t - 188) * 0.75f;
        return 106.0f;
    };
    const auto command = [](float t) { return t >= 120 && t < 180 ? 1.0f : 0.0f; };
    const Found found = replayed(boiler(1000000, 300, raw, command));
    TEST_ASSERT_FALSE(found.heating);
    TEST_ASSERT_TRUE(found.largest <= 0.5f); // the commanded heat explains all of it
}

void test_a_step_of_the_sensor_is_not_found() {
    // A thermocouple that jumps 12 °C and stays there rose, but not as a ramp.
    const auto stays = [](float t) { return t < 120.4f ? 60.0f : 72.0f; };
    const Found stayed = replayed(boiler(1000000, 300, stays, off));
    TEST_ASSERT_FALSE(stayed.heating);
    TEST_ASSERT_TRUE(stayed.largest <= 2.0f); // of the 12 °C, 2 could be a heater: and it is not a ramp either
    const auto returns = [](float t) { return t >= 120.4f && t < 131 ? 75.0f : 60.0f; };
    TEST_ASSERT_FALSE(replayed(boiler(1000000, 300, returns, off)).heating);
    const auto dips = [](float t) { return t >= 120.4f && t < 150 ? 48.0f : 60.0f; };
    TEST_ASSERT_FALSE(replayed(boiler(1000000, 300, dips, off)).heating);
}

// At rest at 40 °C, then upward steps that stay: {seconds after the first, °C}.
static std::function<float(float)> steps(std::initializer_list<std::pair<float, float>> list) {
    const std::vector<std::pair<float, float>> all(list);
    return [all](float t) {
        float raw = 40.0f;
        for (const auto &step : all)
            if (t >= 150.4f + step.first)
                raw += step.second;
        return raw;
    };
}

void test_two_steps_of_the_sensor_are_not_found() {
    // The ramp test looks at one place half-way back, and a reading on two levels passes it: what was there before,
    // a step, and a second step. A heater does not move the reading by more than 2 °C in a second, so what a second
    // rose beyond that is taken off the rise.
    const std::pair<float, float> sizes[] = {{2, 6}, {4, 4}, {5, 5}, {6, 6}, {6, 2}, {15, 15}};
    for (const auto &size : sizes) {
        for (float apart : {2.0f, 5.0f, 8.0f, 12.0f, 20.0f, 30.0f, 40.0f}) {
            const Found found = replayed(boiler(1000000, 300, steps({{0, size.first}, {apart, size.second}}), off));
            TEST_ASSERT_FALSE(found.heating);
            TEST_ASSERT_TRUE(found.largest <= 4.0f); // each step counts for 2 °C at most
        }
    }
}

void test_three_steps_of_the_sensor_are_not_found() {
    for (float apart : {5.0f, 12.0f, 20.0f}) {
        const Found found = replayed(boiler(1000000, 300, steps({{0, 3}, {apart, 3}, {2 * apart, 3}}), off));
        TEST_ASSERT_FALSE(found.heating);
        TEST_ASSERT_TRUE(found.largest <= 6.0f);
    }
}

void test_steps_while_the_boiler_really_heats_do_not_hide_it() {
    // 1 °C/s with nothing commanded, and the sensor jumps 5 °C on the way: found as soon as without the jump.
    const auto raw = [](float t) { return t < 120 ? 25.0f : 25.0f + (t - 120) + (t >= 126.4f ? 5.0f : 0.0f); };
    const Found found = replayed(boiler(1000000, 180, raw, off));
    TEST_ASSERT_TRUE(found.heating);
    TEST_ASSERT_TRUE(secondsAfter(found.firstMs, 1000000, 120) <= 20.0f);
}

void test_a_ramp_has_nothing_taken_off() {
    // The rates a heater makes: the fault's 1 °C/s, and 1.3 °C/s at full power with the sensor's own 0.25 °C steps.
    for (float rate : {0.35f, 1.0f, 1.3f}) {
        Detector detector;
        const auto raw = [=](float t) { return t < 120 ? 25.0f : 25.0f + std::floor((t - 120) * rate * 4.0f) / 4.0f; };
        for (const Report &r : boiler(1000000, 180, raw, off)) {
            if (!detector.add(r))
                continue;
            for (const uncommanded_heat::Rise &rise : detector.evidence().lags)
                TEST_ASSERT_EQUAL_FLOAT(0.0f, rise.jumps);
        }
    }
}

void test_a_boiler_that_heats_faster_than_any_heater_should_is_still_found() {
    // 4 °C/s, as a boiler with no water in it might: counted at 2 °C/s, so found a little later, not missed.
    const Found found = replayed(boiler(1000000, 180, ramp(25, 120, 4.0f), off));
    TEST_ASSERT_TRUE(found.heating);
    TEST_ASSERT_TRUE(secondsAfter(found.firstMs, 1000000, 120) <= 20.0f);
}

void test_a_jump_across_seconds_without_a_reading_is_allowed_their_rise() {
    // 6 s without a report, and the reading 16 °C higher after them. The last second with a reading and the first
    // one after are 7 s apart: 14 °C could be a heater, 2 °C is a jump.
    Detector detector;
    uncommanded_heat::Rise seen;
    for (const Report &r : boiler(1000000, 200, [](float t) { return t < 150 ? 40.0f : 56.0f; }, off)) {
        const float t = static_cast<float>(r.ms - 1000000) / 1000.0f;
        if (t >= 144 && t < 150)
            continue;
        if (detector.add(r) && t >= 154 && t < 155)
            seen = detector.evidence().lags[0];
    }
    TEST_ASSERT_TRUE(seen.known);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 16.0f, seen.rise);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 2.0f, seen.jumps);
}

// ---------------------------------------------------------------------------------------------------------------
// Samples that read low

// The reports with the first sample of every `everyS`-th second reading `depth` lower: the sensor's own fault, of
// which the machine's records hold 2 in 323 s of standby (3.0 °C) and 14 in 451 s of handling (up to 7.8 °C).
static std::vector<Report> withLowSamples(std::vector<Report> reports, float depth, uint32_t everyS) {
    uint32_t lastSecond = 0;
    for (Report &r : reports) {
        const uint32_t second = r.ms / 1000;
        if (second % everyS == 0 && second != lastSecond) {
            r.diagnostics.rawTemperature -= depth;
            lastSecond = second;
        }
    }
    return reports;
}

void test_record_10_is_found_as_soon_with_samples_that_read_low() {
    // A second review's table. Jumps were first measured from each second's lowest sample to the next second's, so a
    // low sample earned the whole way back as a "jump" and the event went unseen: with 2.8 °C every 5 s there was no
    // finding at all. The rule before jumps were taken off found every case here 7.6 to 10.6 s after the trip.
    const replay::Run run = replay::flightRecord("flight-record-10.csv");
    for (float depth : {2.8f, 3.0f, 5.0f, 7.8f}) {
        for (uint32_t every : {5u, 10u, 20u}) {
            const Found found = replayed(withLowSamples(run.reports, depth, every), run.tripMs);
            char what[64];
            snprintf(what, sizeof(what), "%.1f C low every %u s", static_cast<double>(depth), static_cast<unsigned>(every));
            TEST_ASSERT_TRUE_MESSAGE(found.heating, what);
            const float afterTrip = static_cast<float>(static_cast<int32_t>(found.firstMs - run.tripMs)) / 1000.0f;
            TEST_ASSERT_TRUE_MESSAGE(afterTrip >= 6.0f && afterTrip <= 11.0f, what);
        }
    }
}

void test_a_ramp_is_found_as_soon_with_samples_that_read_low() {
    // 1.2 °C/s from rest with nothing commanded: 15 s without low samples. With 5 °C every 5 s it took 44 s, and
    // with 10 °C every 5 s or 15 °C every 10 s it was never found.
    const std::vector<Report> clean = boiler(1000000, 400, ramp(40, 150, 1.2f), off);
    const std::pair<float, uint32_t> cases[] = {{3, 5}, {5, 5}, {5, 10}, {10, 5}, {10, 10}, {15, 10}, {30, 20}};
    for (const auto &c : cases) {
        const Found found = replayed(withLowSamples(clean, c.first, c.second));
        char what[64];
        snprintf(what, sizeof(what), "%.0f C low every %u s", static_cast<double>(c.first), static_cast<unsigned>(c.second));
        TEST_ASSERT_TRUE_MESSAGE(found.heating, what);
        TEST_ASSERT_TRUE_MESSAGE(secondsAfter(found.firstMs, 1000000, 150) <= 20.0f, what);
    }
}

void test_a_low_sample_earns_nothing_on_the_way_back() {
    // At rest, one sample 6 °C low: wherever it sits in the history, lag included, nothing is a jump.
    Detector detector;
    const auto raw = [](float t) { return t >= 150.0f && t < 150.25f ? 34.0f : 40.0f; };
    for (const Report &r : boiler(1000000, 300, raw, off)) {
        if (!detector.add(r))
            continue;
        for (const uncommanded_heat::Rise &rise : detector.evidence().lags)
            TEST_ASSERT_EQUAL_FLOAT(0.0f, rise.jumps);
    }
}

void test_a_reading_that_fell_and_came_back_has_not_jumped() {
    // Cold water at the sensor during a flush: 12 °C down for 8 s and back within a second. Back at the level it
    // had, it has not risen at all.
    const auto raw = [](float t) { return t >= 150.0f && t < 158.0f ? 88.0f : 100.0f; };
    Detector detector;
    float largest = 0.0f;
    for (const Report &r : boiler(1000000, 150 + 19, raw, off)) { // while the level it fell from is still in the lag
        if (!detector.add(r))
            continue;
        largest = std::max(largest, detector.evidence().lags[0].jumps);
    }
    TEST_ASSERT_EQUAL_FLOAT(0.0f, largest);
}

// Each sample up to `steps` steps of the sensor's converter (0.25 °C) above or below `raw`.
static std::vector<Report> flickering(std::vector<Report> reports, int steps, uint32_t seed) {
    uint32_t state = seed * 2654435761u + 1u;
    for (Report &r : reports) {
        state = state * 1664525u + 1013904223u;
        const int offset = static_cast<int>((state >> 16) % static_cast<uint32_t>(2 * steps + 1)) - steps;
        r.diagnostics.rawTemperature += 0.25f * static_cast<float>(offset);
    }
    return reports;
}

void test_steps_of_a_sensor_that_flickers_are_not_found() {
    // A level that only moved up when the reading was at or above it is rarely reached again exactly by a sensor
    // that flickers, so the allowance grew until the step came and the step earned nothing: two steps were found
    // again in a fifth of these runs. A second within LEVEL_NOISE of the level is at it.
    const std::pair<float, float> sizes[] = {{2, 6}, {4, 4}, {5, 5}, {6, 6}};
    for (int flicker : {1, 2}) {
        for (const auto &size : sizes) {
            for (float apart : {5.0f, 8.0f, 12.0f, 20.0f, 30.0f, 40.0f}) {
                for (uint32_t seed = 1; seed <= 10; seed++) {
                    const std::vector<Report> clean = boiler(1000000, 300, steps({{0, size.first}, {apart, size.second}}), off);
                    const Found found = replayed(flickering(clean, flicker, seed));
                    TEST_ASSERT_FALSE(found.heating);
                    TEST_ASSERT_TRUE(found.largest <= 6.0f);
                }
            }
        }
    }
}

void test_the_verdict_does_not_depend_on_the_report_rate() {
    // The machine sends 4 reports a second, the simulator 10, the 1 Hz history one.
    const int rates[] = {1, 4, 10};
    float first = 0.0f;
    for (const int rate : rates) {
        const Found found = replayed(boiler(1000000, 180, ramp(25, 120, 1.0f), off, rate));
        TEST_ASSERT_TRUE(found.heating);
        const float after = secondsAfter(found.firstMs, 1000000, 120);
        if (rate == 1)
            first = after;
        TEST_ASSERT_FLOAT_WITHIN(3.0f, first, after);
    }
}

// ---------------------------------------------------------------------------------------------------------------
// What the display does not know counts as heating

void test_a_controller_without_diagnostics_is_never_found() {
    // Stock controller firmware says nothing of its heater, so nothing can be held against it.
    std::vector<Report> reports = boiler(1000000, 300, ramp(25, 120, 1.0f), off);
    for (Report &r : reports)
        r.hasDiagnostics = false;
    const Found found = replayed(reports);
    TEST_ASSERT_FALSE(found.heating);
    TEST_ASSERT_TRUE(found.largest == NONE); // no readings: its temperature is not the controller's own sample
}

void test_a_bench_board_with_no_thermocouple_is_never_found() {
    // No sensor: the raw sample is 0 or not a number and fault value 2 (sensor error) is set.
    std::vector<Report> reports = boiler(1000000, 300, ramp(25, 120, 1.0f), off);
    for (size_t i = 0; i < reports.size(); i++) {
        reports[i].diagnostics.faults = 3;
        reports[i].diagnostics.rawTemperature = i % 2 == 0 ? 0.0f : std::numeric_limits<float>::quiet_NaN();
    }
    TEST_ASSERT_TRUE(replayed(reports).largest == NONE);
    // A good-looking sample with the sensor in its error state is no reading either.
    for (Report &r : reports)
        r.diagnostics.rawTemperature = 25.0f + static_cast<float>(r.ms - 1000000) / 1000.0f;
    TEST_ASSERT_TRUE(replayed(reports).largest == NONE);
}

void test_failed_reads_and_the_trip_latch_do_not_hide_the_reading() {
    // Fault value 1 (a read failed in the last 5 s) and 4 (the over-temperature latch) leave the newest sample good.
    for (const uint8_t faults : {uint8_t{1}, uint8_t{4}, uint8_t{5}}) {
        std::vector<Report> reports = boiler(1000000, 180, ramp(150, 120, 1.0f), off);
        for (Report &r : reports)
            r.diagnostics.faults = faults;
        TEST_ASSERT_TRUE(replayed(reports).heating);
    }
}

void test_seconds_before_the_first_report_count_as_heater_on() {
    Detector detector;
    for (const Report &r : boiler(1000000, 30.5f, [](float) { return 25.0f; }, off))
        detector.add(r);
    // 30 whole seconds reported off; the rule looks back 40 s at the short lag and 65 s at the long one.
    const Evidence e = detector.evidence();
    TEST_ASSERT_TRUE(e.lags[0].known);
    TEST_ASSERT_EQUAL_FLOAT(10.0f, e.lags[0].onSeconds);
    TEST_ASSERT_FALSE(e.lags[1].known); // nothing from 45 s back yet
}

void test_a_display_that_starts_beside_a_heating_boiler_waits_for_its_history() {
    // Heating at 1 °C/s from the first report: not found while the unknown seconds could explain it.
    const Found found = replayed(boiler(1000000, 120, ramp(25, 0, 1.0f), off));
    TEST_ASSERT_TRUE(found.heating);
    const float after = secondsAfter(found.firstMs, 1000000, 0);
    TEST_ASSERT_TRUE(after >= 30.0f && after <= 45.0f);
}

void test_seconds_without_a_report_count_as_heater_on() {
    // The link drops for 6 s while the boiler climbs. Those 6 s are charged as full power (12 °C), and the seconds
    // with no reading give no verdict: found later, not never and not at once.
    std::vector<Report> reports;
    for (const Report &r : boiler(1000000, 200, ramp(25, 120, 1.0f), off)) {
        const float t = static_cast<float>(r.ms - 1000000) / 1000.0f;
        if (t < 126 || t >= 132)
            reports.push_back(r);
    }
    const Found found = replayed(reports);
    TEST_ASSERT_TRUE(found.heating);
    const float after = secondsAfter(found.firstMs, 1000000, 120);
    TEST_ASSERT_TRUE(after > 20.0f && after <= 45.0f);
}

void test_the_command_of_a_second_is_the_highest_reported_in_it() {
    Detector detector;
    for (uint32_t s = 0; s < 50; s++) {
        detector.add(report(1000000 + s * 1000, 25.0f, 0.0f));
        detector.add(report(1000000 + s * 1000 + 250, 25.0f, s == 40 ? 0.6f : 0.0f));
        detector.add(report(1000000 + s * 1000 + 500, 25.0f, s == 40 ? 0.2f : 0.0f));
    }
    TEST_ASSERT_EQUAL_FLOAT(0.6f, detector.evidence().lags[0].onSeconds);
}

void test_an_on_fraction_out_of_range_is_clamped_and_one_that_is_no_number_is_on() {
    TEST_ASSERT_EQUAL_FLOAT(1.0f, uncommanded_heat::commandedOn(report(0, 25.0f, 7.0f)));
    TEST_ASSERT_EQUAL_FLOAT(0.0f, uncommanded_heat::commandedOn(report(0, 25.0f, -1.0f)));
    TEST_ASSERT_EQUAL_FLOAT(1.0f, uncommanded_heat::commandedOn(report(0, 25.0f, std::numeric_limits<float>::quiet_NaN())));
}

void test_no_reports_no_evidence() {
    Detector detector;
    float excess;
    TEST_ASSERT_FALSE(detector.evidence().excess(&excess));
    TEST_ASSERT_FALSE(detector.evidence().heating());
    TEST_ASSERT_FALSE(detector.evidence().atRest());
}

void test_a_long_silence_forgets_the_history() {
    // Cold, then nothing for three minutes, then hot and steady: two readings 100 °C apart that no ramp joins.
    std::vector<Report> reports = boiler(1000000, 100, [](float) { return 25.0f; }, off);
    const std::vector<Report> later = boiler(1280000, 100, [](float) { return 125.0f; }, off);
    reports.insert(reports.end(), later.begin(), later.end());
    const Found found = replayed(reports);
    TEST_ASSERT_FALSE(found.heating);
    TEST_ASSERT_TRUE(found.largest <= 0.0f);
}

void test_the_uptime_wrapping_forgets_the_history_and_nothing_else() {
    // The display's millisecond clock wraps after 49.7 days. The boiler is at rest across it, then the heater comes on.
    const uint32_t start = 0u - 100000u; // 100 s before the wrap
    const Found found = replayed(boiler(start, 300, ramp(25, 220, 1.0f), off));
    TEST_ASSERT_TRUE(found.heating);
    const float after = static_cast<float>(found.firstMs) / 1000.0f - 120.0f; // the ramp starts 120 s after the wrap
    TEST_ASSERT_TRUE(after >= 10.0f && after <= 20.0f);
    // And a boiler at rest across the wrap is not found.
    TEST_ASSERT_FALSE(replayed(boiler(start, 300, [](float) { return 25.0f; }, off)).heating);
}

// ---------------------------------------------------------------------------------------------------------------
// The alarm

// Feeds the reports; returns how many of them raised the alarm and, through `firstMs`, when the first did.
static int feed(Monitor &monitor, const std::vector<Report> &reports, uint32_t *firstMs = nullptr) {
    int raised = 0;
    for (const Report &r : reports) {
        if (!monitor.add(r))
            continue;
        if (raised++ == 0 && firstMs != nullptr)
            *firstMs = r.ms;
    }
    return raised;
}

// Heater on from 120 s for `heatS`, then cooling slowly, for `totalS` in all.
static std::vector<Report> episode(uint32_t fromMs, float heatS, float totalS) {
    return boiler(fromMs, totalS, [=](float t) {
        if (t < 120)
            return 25.0f;
        if (t < 120 + heatS)
            return 25.0f + (t - 120);
        return 25.0f + heatS - (t - 120 - heatS) * 0.05f;
    }, off);
}

void test_the_alarm_is_raised_once_and_stays() {
    Monitor monitor;
    TEST_ASSERT_FALSE(monitor.latched());
    uint32_t firstMs = 0;
    const std::vector<Report> reports = episode(1000000, 60, 600);
    TEST_ASSERT_EQUAL(1, feed(monitor, reports, &firstMs)); // told once, though the rule holds for many seconds
    TEST_ASSERT_TRUE(secondsAfter(firstMs, 1000000, 120) <= 20.0f);
    TEST_ASSERT_TRUE(monitor.latched()); // the boiler has been cooling for seven minutes: still up
    TEST_ASSERT_TRUE(monitor.status(reports.back().ms).latched);
}

void test_normal_use_raises_no_alarm() {
    Monitor monitor;
    TEST_ASSERT_EQUAL(0, feed(monitor, replay::history("steam-heat-up.csv").reports));
    TEST_ASSERT_FALSE(monitor.latched());
    TEST_ASSERT_EQUAL(static_cast<int>(Ack::NotLatched), static_cast<int>(monitor.acknowledge(0)));
}

void test_the_alarm_cannot_be_acknowledged_while_the_boiler_heats() {
    Monitor monitor;
    const std::vector<Report> reports = episode(1000000, 60, 170); // still climbing at the end
    TEST_ASSERT_EQUAL(1, feed(monitor, reports));
    const Status status = monitor.status(reports.back().ms);
    TEST_ASSERT_TRUE(status.latched);
    TEST_ASSERT_FALSE(status.canAcknowledge);
    TEST_ASSERT_EQUAL_UINT32(0, status.waitSeconds);
    TEST_ASSERT_EQUAL(static_cast<int>(Ack::NotAtRest), static_cast<int>(monitor.acknowledge(reports.back().ms)));
    TEST_ASSERT_TRUE(monitor.latched());
}

void test_the_alarm_can_be_acknowledged_after_two_minutes_at_rest() {
    Monitor monitor;
    // Heat ends 180 s in. "At rest" needs the reading no higher than any from 45 s back: some 45 s after the peak.
    const std::vector<Report> reports = episode(1000000, 60, 420);
    uint32_t canFromMs = 0, waitSeen = 0;
    for (const Report &r : reports) {
        monitor.add(r);
        const Status status = monitor.status(r.ms);
        if (status.waitSeconds > 0)
            waitSeen = std::max(waitSeen, status.waitSeconds);
        if (status.canAcknowledge && canFromMs == 0)
            canFromMs = r.ms;
    }
    TEST_ASSERT_TRUE(canFromMs != 0);
    const float afterPeak = secondsAfter(canFromMs, 1000000, 180);
    TEST_ASSERT_TRUE(afterPeak >= 120.0f + 40.0f && afterPeak <= 120.0f + 55.0f);
    TEST_ASSERT_TRUE(waitSeen >= 115 && waitSeen <= 119); // the wait was counted down from two minutes
    TEST_ASSERT_EQUAL(static_cast<int>(Ack::Cleared), static_cast<int>(monitor.acknowledge(reports.back().ms)));
    TEST_ASSERT_FALSE(monitor.latched());
    TEST_ASSERT_EQUAL(static_cast<int>(Ack::NotLatched), static_cast<int>(monitor.acknowledge(reports.back().ms)));
}

void test_an_acknowledged_alarm_is_raised_again_when_the_heater_disobeys_again() {
    Monitor monitor;
    const std::vector<Report> first = episode(1000000, 60, 420);
    TEST_ASSERT_EQUAL(1, feed(monitor, first));
    TEST_ASSERT_EQUAL(static_cast<int>(Ack::Cleared), static_cast<int>(monitor.acknowledge(first.back().ms)));
    // Ten seconds later the same again, from where the boiler now is.
    const float base = first.back().diagnostics.rawTemperature;
    const std::vector<Report> second = boiler(first.back().ms + 250, 60, ramp(base, 10, 1.0f), off);
    uint32_t firstMs = 0;
    TEST_ASSERT_EQUAL(1, feed(monitor, second, &firstMs));
    TEST_ASSERT_TRUE(secondsAfter(firstMs, first.back().ms + 250, 10) <= 20.0f);
    TEST_ASSERT_TRUE(monitor.latched());
}

void test_reports_that_stop_end_the_chance_to_acknowledge() {
    Monitor monitor;
    const std::vector<Report> reports = episode(1000000, 60, 420);
    feed(monitor, reports);
    const uint32_t last = reports.back().ms;
    TEST_ASSERT_TRUE(monitor.status(last + 3000).canAcknowledge);
    TEST_ASSERT_FALSE(monitor.status(last + 3001).canAcknowledge); // the controller link is gone: nothing is known of now
    TEST_ASSERT_EQUAL(static_cast<int>(Ack::NotAtRest), static_cast<int>(monitor.acknowledge(last + 60000)));
    TEST_ASSERT_TRUE(monitor.latched());
    // A clock read just before the newest report arrived is not a report from the future.
    TEST_ASSERT_TRUE(monitor.status(last - 200).canAcknowledge);
}

// A restored alarm beside a boiler at `raw(t)`, reports four times a second except where `silent(t)`. Returns the
// seconds after the first report at which the alarm could first be acknowledged from `watchFrom` on, or -1.
static float acknowledgeableAfter(float seconds, const std::function<float(float)> &raw, const std::function<bool(float)> &silent,
                                  float watchFrom = 0.0f, const std::function<uint8_t(float)> &faults = nullptr) {
    Monitor monitor;
    monitor.restore(true, 1000000);
    for (const Report &r : boiler(1000000, seconds, raw, off)) {
        const float t = static_cast<float>(r.ms - 1000000) / 1000.0f;
        if (silent(t))
            continue;
        Report sent = r;
        if (faults)
            sent.diagnostics.faults = faults(t);
        monitor.add(sent);
        if (t >= watchFrom && monitor.status(sent.ms).canAcknowledge)
            return t;
    }
    return -1.0f;
}

static float cold(float) { return 22.0f; }
static bool never(float) { return false; }

void test_a_gap_in_the_reports_pauses_the_two_minutes() {
    // Steady reports: 45 s of history, 3 s of "now", then the two minutes.
    const float steady = acknowledgeableAfter(600, cold, never);
    TEST_ASSERT_TRUE(steady >= 165.0f && steady <= 172.0f);
    // 1.25 s without a report once the count is full: acknowledgeable with the first report after it, not 122 s later.
    const float afterGap = acknowledgeableAfter(600, cold, [](float t) { return t >= 300.0f && t < 301.25f; }, 300.0f);
    TEST_ASSERT_TRUE(afterGap >= 301.25f && afterGap < 301.75f);
    // The same gap half-way through the count costs the seconds the rule lacked its samples, no more.
    const float gapInCount = acknowledgeableAfter(600, cold, [](float t) { return t >= 100.0f && t < 101.25f; });
    TEST_ASSERT_TRUE(gapInCount >= steady && gapInCount <= steady + 6.0f);
}

void test_a_second_of_failed_reads_pauses_the_two_minutes() {
    const float steady = acknowledgeableAfter(600, cold, never);
    // Fault value 2 for one second: reports arrive, none has a sample.
    const auto failing = [](float t) -> uint8_t { return t >= 110.0f && t < 111.0f ? 2 : 0; };
    const float after = acknowledgeableAfter(600, cold, never, 0.0f, failing);
    TEST_ASSERT_TRUE(after >= steady && after <= steady + 6.0f);
}

void test_a_link_that_stalls_regularly_does_not_keep_the_alarm_up_for_ever() {
    // The count used to start again at every stall, so one every 110 s or less meant never.
    for (int every : {30, 60, 100, 110}) {
        const auto stalled = [=](float t) { return std::fmod(t, static_cast<float>(every)) < 1.5f; };
        const float after = acknowledgeableAfter(900, cold, stalled);
        TEST_ASSERT_TRUE(after > 0.0f && after <= 200.0f);
    }
}

void test_half_the_reports_lost_still_lets_the_alarm_be_acknowledged() {
    // Every second report gone, and a whole second gone in every seven.
    const float after = acknowledgeableAfter(900, cold, [](float t) {
        return static_cast<int>(t * 4.0f) % 2 == 1 || static_cast<int>(t) % 7 == 3;
    });
    TEST_ASSERT_TRUE(after > 0.0f && after <= 400.0f);
}

void test_a_boiler_that_rose_during_a_gap_starts_the_two_minutes_again() {
    // At rest and counted for about 100 s, then 10 s of silence in which the boiler gained 5 °C.
    const auto raw = [](float t) { return t < 160.0f ? 22.0f : 27.0f; };
    const auto silent = [](float t) { return t >= 150.0f && t < 160.0f; };
    const float after = acknowledgeableAfter(600, raw, silent);
    // Not at the 170 s a boiler at rest gets: the rise is seen when the reports return, and two minutes follow the
    // 45 s it takes the new level to become the old one.
    TEST_ASSERT_TRUE(after >= 160.0f + 45.0f + 120.0f && after <= 160.0f + 45.0f + 120.0f + 8.0f);
}

void test_a_silence_longer_than_the_history_starts_the_two_minutes_again() {
    // Counted for about 100 s, then 95 s of silence in which the boiler gained 30 °C and stopped. Nothing of the rise
    // is left in the history when the reports return, so the count does not go on from 100.
    const auto raw = [](float t) { return t < 245.0f ? 22.0f : 52.0f; };
    const auto silent = [](float t) { return t >= 150.0f && t < 245.0f; };
    const float after = acknowledgeableAfter(600, raw, silent);
    TEST_ASSERT_TRUE(after >= 245.0f + 45.0f + 120.0f && after <= 245.0f + 45.0f + 120.0f + 8.0f);
}

void test_a_silence_that_leaves_no_earlier_reading_to_compare_with_starts_the_two_minutes_again() {
    // The count at about 112, then 88 s of silence in which the boiler gained 30 °C and stopped. The history is not
    // dropped (that takes more than 90 s), but by the first second the rule can judge again every reading from
    // before the silence has left the 45 to 90 s it compares with: the rise is as unseen as after a longer one. The
    // count used to go on, and the alarm could be acknowledged 53 s after the reports returned.
    for (float silence : {87.0f, 88.0f, 89.0f, 90.0f}) {
        const auto raw = [=](float t) { return t < 160.0f + silence ? 22.0f : 52.0f; };
        const auto silent = [=](float t) { return t >= 160.0f && t < 160.0f + silence; };
        const float after = acknowledgeableAfter(700, raw, silent) - (160.0f + silence);
        TEST_ASSERT_TRUE(after >= 45.0f + 120.0f && after <= 45.0f + 120.0f + 8.0f);
    }
}

void test_a_silence_of_a_minute_with_the_boiler_as_it_was_does_not_start_the_two_minutes_again() {
    // Readings from before the silence are still among those the boiler is compared with: the count goes on.
    const float after = acknowledgeableAfter(700, cold, [](float t) { return t >= 160.0f && t < 220.0f; });
    TEST_ASSERT_TRUE(after >= 220.0f && after <= 220.0f + 15.0f);
    // And had the boiler risen in that minute, the first judged second would have said so.
    const auto rose = [](float t) { return t < 220.0f ? 22.0f : 52.0f; };
    const float afterRise = acknowledgeableAfter(700, rose, [](float t) { return t >= 160.0f && t < 220.0f; });
    TEST_ASSERT_TRUE(afterRise >= 220.0f + 45.0f + 120.0f);
}

void test_raising_the_alarm_starts_the_two_minutes_again() {
    // At rest for five minutes: the count is full, alarm or no alarm. 89 s of silence, then the heater comes on. The
    // short lag finds it while the long one, which "at rest" is judged by, still has nothing to compare with, so
    // nothing had set the count back: the fresh alarm could be acknowledged for 12 s, and was then raised again.
    Monitor monitor;
    int raised = 0;
    uint32_t raisedMs = 0;
    for (const Report &r : boiler(1000000, 300, [](float) { return 100.0f; }, off))
        monitor.add(r);
    for (const Report &r : boiler(1000000 + 389000, 60, ramp(100, 0, 1.2f), off)) {
        if (monitor.add(r)) {
            raised++;
            raisedMs = r.ms;
        }
        if (monitor.latched()) {
            TEST_ASSERT_FALSE(monitor.status(r.ms).canAcknowledge);
            TEST_ASSERT_EQUAL(static_cast<int>(Ack::NotAtRest), static_cast<int>(monitor.acknowledge(r.ms)));
        }
    }
    TEST_ASSERT_EQUAL(1, raised);
    TEST_ASSERT_TRUE(raisedMs != 0);
}

void test_an_alarm_restored_at_start_needs_readings_before_it_can_be_acknowledged() {
    Monitor monitor;
    monitor.restore(true, 0); // as stored before the restart
    TEST_ASSERT_TRUE(monitor.latched());
    TEST_ASSERT_FALSE(monitor.status(5000).canAcknowledge); // no report yet
    TEST_ASSERT_EQUAL(static_cast<int>(Ack::NotAtRest), static_cast<int>(monitor.acknowledge(5000)));
    // A cold boiler at rest: 45 s of history, 3 s of "now", then two minutes.
    uint32_t canFromMs = 0, lastMs = 0;
    for (const Report &r : boiler(5000, 300, [](float) { return 22.0f; }, off)) {
        TEST_ASSERT_FALSE(monitor.add(r)); // restored, not raised again
        if (monitor.status(r.ms).canAcknowledge && canFromMs == 0)
            canFromMs = r.ms;
        lastMs = r.ms;
    }
    const float after = static_cast<float>(canFromMs - 5000) / 1000.0f;
    TEST_ASSERT_TRUE(after >= 165.0f && after <= 172.0f);
    TEST_ASSERT_EQUAL(static_cast<int>(Ack::Cleared), static_cast<int>(monitor.acknowledge(lastMs))); // checked
    monitor.restore(false, lastMs);
    TEST_ASSERT_FALSE(monitor.latched());
}

// ---------------------------------------------------------------------------------------------------------------
// An alarm the display cannot check

// A report from a controller that sends no diagnostics.
static Report plain(uint32_t ms, float temperature) {
    Report r;
    r.ms = ms;
    r.temperature = temperature;
    return r;
}

void test_an_alarm_with_no_link_can_be_acknowledged_after_two_minutes() {
    Monitor monitor;
    monitor.restore(true, 7000); // the display started 7 s ago with the alarm stored; the controller never connects
    Status status = monitor.status(7000 + 119999);
    TEST_ASSERT_FALSE(status.canAcknowledge);
    TEST_ASSERT_FALSE(status.unread);
    TEST_ASSERT_EQUAL(static_cast<int>(Ack::NotAtRest), static_cast<int>(monitor.acknowledge(7000 + 119999)));
    status = monitor.status(7000 + 120000);
    TEST_ASSERT_TRUE(status.canAcknowledge);
    TEST_ASSERT_TRUE(status.unread); // and the display says it could not check
    TEST_ASSERT_EQUAL(0, status.waitSeconds);
    // Cleared, and told apart from an acknowledgement with the boiler at rest: nothing was checked.
    TEST_ASSERT_EQUAL(static_cast<int>(Ack::ClearedUnchecked), static_cast<int>(monitor.acknowledge(7000 + 120000)));
    TEST_ASSERT_FALSE(monitor.latched());
}

void test_an_unchecked_acknowledgement_stays_on_record_until_the_alarm_is_raised_again() {
    using uncommanded_heat::Alarm;
    Monitor monitor;
    monitor.restore(true, 1000000);
    TEST_ASSERT_EQUAL(1, static_cast<int>(monitor.alarm())); // the flight record's `alarm` column: up
    TEST_ASSERT_EQUAL(static_cast<int>(Ack::ClearedUnchecked), static_cast<int>(monitor.acknowledge(1000000 + 120000)));
    TEST_ASSERT_EQUAL(2, static_cast<int>(monitor.alarm()));
    TEST_ASSERT_FALSE(monitor.latched()); // heat is commanded again when asked
    TEST_ASSERT_EQUAL(static_cast<int>(Ack::NotLatched), static_cast<int>(monitor.acknowledge(1000000 + 121000)));
    // Readings return and the boiler is rising with nothing commanded: found as ever, and the record shows 2, then 1.
    uint32_t firstMs = 0;
    const std::vector<Report> rising = boiler(1000000 + 125000, 60, ramp(60, 0, 1.2f), off);
    for (const Report &r : rising) {
        const bool raised = monitor.add(r);
        if (raised && firstMs == 0)
            firstMs = r.ms;
        TEST_ASSERT_EQUAL(firstMs == 0 ? 2 : 1, static_cast<int>(monitor.alarm()));
    }
    TEST_ASSERT_TRUE(firstMs != 0);
    TEST_ASSERT_EQUAL(static_cast<int>(Alarm::Up), static_cast<int>(monitor.alarm()));
}

void test_a_checked_acknowledgement_leaves_nothing_on_record() {
    Monitor monitor;
    const std::vector<Report> reports = episode(1000000, 60, 420);
    TEST_ASSERT_EQUAL(1, feed(monitor, reports));
    TEST_ASSERT_EQUAL(1, static_cast<int>(monitor.alarm()));
    TEST_ASSERT_EQUAL(static_cast<int>(Ack::Cleared), static_cast<int>(monitor.acknowledge(reports.back().ms)));
    TEST_ASSERT_EQUAL(0, static_cast<int>(monitor.alarm()));
}

void test_an_alarm_beside_a_controller_without_diagnostics_can_be_acknowledged_after_two_minutes() {
    // Stock firmware, or an older build of the fork's: reports arrive, none says anything the rule can use. The
    // display could not have raised the alarm beside it, and could never clear a restored one.
    Monitor monitor;
    monitor.restore(true, 1000000);
    uint32_t canFromMs = 0;
    for (uint32_t ms = 1000000; ms < 1000000 + 300000; ms += 250) {
        TEST_ASSERT_FALSE(monitor.add(plain(ms, 90.0f)));
        const Status status = monitor.status(ms);
        TEST_ASSERT_EQUAL(status.canAcknowledge, status.unread);
        if (status.canAcknowledge && canFromMs == 0)
            canFromMs = ms;
    }
    TEST_ASSERT_EQUAL_UINT32(1000000 + 120000, canFromMs);
}

void test_an_alarm_with_the_sensor_in_its_error_state_can_be_acknowledged_after_two_minutes() {
    Monitor monitor;
    const std::vector<Report> reports = episode(1000000, 60, 200);
    TEST_ASSERT_EQUAL(1, feed(monitor, reports)); // raised, and still hot
    const uint32_t last = reports.back().ms;
    TEST_ASSERT_FALSE(monitor.status(last).canAcknowledge);
    // The thermocouple fails: fault value 2 from here on.
    uint32_t canFromMs = 0;
    for (uint32_t ms = last + 250; ms < last + 200000; ms += 250) {
        monitor.add(report(ms, 0.0f, 0.0f, 2));
        if (monitor.status(ms).canAcknowledge && canFromMs == 0)
            canFromMs = ms;
    }
    TEST_ASSERT_EQUAL_UINT32(last + 120000, canFromMs); // two minutes after the last reading
    TEST_ASSERT_TRUE(monitor.status(canFromMs).unread);
}

void test_one_reading_ends_the_blind_acknowledgement() {
    // Blind for 200 s, then a fork controller's reports: a boiler that is rising. The first reading ends it, before
    // the rule can judge anything: a display that reads the boiler does not say it cannot.
    Monitor monitor;
    monitor.restore(true, 1000000);
    TEST_ASSERT_TRUE(monitor.status(1000000 + 200000).unread);
    for (const Report &r : boiler(1000000 + 200000, 120, [](float t) { return 60.0f + t; }, off)) {
        monitor.add(r);
        const Status status = monitor.status(r.ms);
        TEST_ASSERT_FALSE(status.unread);
        TEST_ASSERT_FALSE(status.canAcknowledge);
    }
    TEST_ASSERT_EQUAL(static_cast<int>(Ack::NotAtRest), static_cast<int>(monitor.acknowledge(1200000 + 119750)));
}

void test_readings_that_return_after_a_long_silence_are_not_blindness() {
    // 95 s of silence, then readings: for 48 s the rule has no verdict yet. That is not a boiler that cannot be read.
    Monitor monitor;
    monitor.restore(true, 1000000);
    for (const Report &r : boiler(1000000, 400, cold, off)) {
        const float t = static_cast<float>(r.ms - 1000000) / 1000.0f;
        if (t >= 150.0f && t < 245.0f)
            continue;
        monitor.add(r);
        TEST_ASSERT_FALSE(monitor.status(r.ms).unread);
    }
}

void test_a_short_silence_is_not_blindness() {
    Monitor monitor;
    const std::vector<Report> reports = episode(1000000, 60, 170); // raised, and still rising at the end
    TEST_ASSERT_EQUAL(1, feed(monitor, reports));
    const uint32_t last = reports.back().ms;
    for (uint32_t after : {4000u, 10000u, 60000u, 119000u}) {
        TEST_ASSERT_FALSE(monitor.status(last + after).canAcknowledge);
        TEST_ASSERT_EQUAL(static_cast<int>(Ack::NotAtRest), static_cast<int>(monitor.acknowledge(last + after)));
    }
    TEST_ASSERT_TRUE(monitor.latched());
}

void test_blindness_is_counted_across_the_wrap_and_for_any_length_of_time() {
    Monitor monitor;
    const uint32_t restoredAt = std::numeric_limits<uint32_t>::max() - 59999; // a minute before the wrap
    monitor.restore(true, restoredAt);
    TEST_ASSERT_FALSE(monitor.status(restoredAt + 119999).canAcknowledge); // a minute after it
    TEST_ASSERT_TRUE(monitor.status(restoredAt + 120000).unread);
    // 30 days on: still. A signed difference would say the restore is in the future.
    TEST_ASSERT_TRUE(monitor.status(restoredAt + 30u * 24u * 3600u * 1000u).unread);
    // A clock read just before the restore took the lock is not 49.7 days of blindness.
    TEST_ASSERT_FALSE(monitor.status(restoredAt - 200).canAcknowledge);
}

void test_record_10_can_never_be_acknowledged_while_it_lasts() {
    // The boiler paused for 39 s between its two climbs with the switch still on. Two minutes at rest is longer
    // than that, and than anything else in the three minutes the record holds after the trip.
    const replay::Run run = replay::flightRecord("flight-record-10.csv");
    Monitor monitor;
    int raised = 0;
    for (const Report &r : run.reports) {
        raised += monitor.add(r) ? 1 : 0;
        TEST_ASSERT_FALSE(monitor.status(r.ms).canAcknowledge);
    }
    TEST_ASSERT_EQUAL(1, raised);
}

void test_the_event_at_one_sample_a_second_can_be_acknowledged_two_minutes_after_the_switch_went_off() {
    const replay::Run run = replay::history("fault-1-hz.csv", 0);
    Monitor monitor;
    uint32_t canFromMs = 0;
    for (const Report &r : run.reports) {
        monitor.add(r);
        if (monitor.status(r.ms).canAcknowledge && canFromMs == 0)
            canFromMs = r.ms;
    }
    // The switch went off at t_s 287 and the reading peaked 13 s later.
    TEST_ASSERT_TRUE(canFromMs >= (287 + 120) * 1000u && canFromMs <= (287 + 170) * 1000u);
}

void test_the_reasons_an_acknowledgement_is_refused() {
    TEST_ASSERT_NULL(uncommanded_heat::reason(Ack::Cleared));
    TEST_ASSERT_NULL(uncommanded_heat::reason(Ack::ClearedUnchecked));
    TEST_ASSERT_TRUE(uncommanded_heat::cleared(Ack::Cleared) && uncommanded_heat::cleared(Ack::ClearedUnchecked));
    TEST_ASSERT_FALSE(uncommanded_heat::cleared(Ack::NotAtRest) || uncommanded_heat::cleared(Ack::NotLatched));
    TEST_ASSERT_EQUAL_STRING("notAtRest", uncommanded_heat::reason(Ack::NotAtRest));
    TEST_ASSERT_EQUAL_STRING("notLatched", uncommanded_heat::reason(Ack::NotLatched));
}

// ---------------------------------------------------------------------------------------------------------------
// Storage

using uncommanded_heat::StoredAlarm;

void test_the_alarm_is_written_when_storage_holds_something_else() {
    StoredAlarm stored;
    TEST_ASSERT_FALSE(stored.due(false, 1000)); // nothing stored, no alarm
    TEST_ASSERT_TRUE(stored.due(true, 1000));   // raised
    stored.wrote(true, true, 1000);
    TEST_ASSERT_FALSE(stored.due(true, 1001));
    TEST_ASSERT_TRUE(stored.due(false, 200000)); // acknowledged
    stored.wrote(false, true, 200000);
    TEST_ASSERT_FALSE(stored.due(false, 200001));
}

void test_an_alarm_restored_at_start_is_not_written_again() {
    StoredAlarm stored;
    stored.restore(true);
    TEST_ASSERT_FALSE(stored.due(true, 0));
    TEST_ASSERT_TRUE(stored.due(false, 0));
}

void test_a_write_that_failed_is_tried_again_after_five_seconds() {
    StoredAlarm stored;
    stored.wrote(true, false, 10000);
    TEST_ASSERT_FALSE(stored.due(true, 10001));
    TEST_ASSERT_FALSE(stored.due(true, 14999));
    TEST_ASSERT_TRUE(stored.due(true, 15000));
    stored.wrote(true, false, 15000); // and again
    TEST_ASSERT_FALSE(stored.due(true, 19999));
    TEST_ASSERT_TRUE(stored.due(true, 20000));
    stored.wrote(true, true, 20000);
    TEST_ASSERT_FALSE(stored.due(true, 30000));
    TEST_ASSERT_TRUE(stored.due(false, 30000)); // a write that worked leaves no wait behind
}

void test_the_alarm_is_written_however_long_the_display_has_been_up() {
    // The display unplugged after an alarm starts without it if this write is skipped. A wait that compares times
    // with a signed difference skips every write from 24.9 days of uptime (2^31 ms) to the wrap at 49.7.
    const uint32_t day = 24u * 3600u * 1000u;
    for (uint32_t days : {1u, 24u, 25u, 30u, 49u}) {
        StoredAlarm raised;
        TEST_ASSERT_TRUE(raised.due(true, days * day));
        StoredAlarm acknowledged;
        acknowledged.restore(true);
        TEST_ASSERT_TRUE(acknowledged.due(false, days * day));
    }
    // And a write that failed long ago does not hold one back now.
    StoredAlarm stored;
    stored.wrote(true, false, 1000);
    TEST_ASSERT_TRUE(stored.due(true, 30u * day));
}

void test_a_retry_waits_across_the_wrap_of_the_clock() {
    StoredAlarm stored;
    const uint32_t failedAt = std::numeric_limits<uint32_t>::max() - 1999; // 2 s before the wrap
    stored.wrote(true, false, failedAt);
    TEST_ASSERT_FALSE(stored.due(true, failedAt + 1999));
    TEST_ASSERT_FALSE(stored.due(true, 2999)); // 4.999 s after the failure
    TEST_ASSERT_TRUE(stored.due(true, 3000));
}

// ---------------------------------------------------------------------------------------------------------------
// The words

static bool contains(const char *text, const char *part) { return std::strstr(text, part) != nullptr; }

void test_the_alarm_says_what_happened_and_what_to_do() {
    const boiler_fault::Fault fault = boiler_fault::describe(false, 0, true);
    TEST_ASSERT_TRUE(fault.present);
    TEST_ASSERT_TRUE(fault.acknowledgeable);
    TEST_ASSERT_EQUAL_STRING("Heater is not obeying", fault.text.title);
    TEST_ASSERT_TRUE(contains(fault.text.detail, "commanded off"));
    TEST_ASSERT_TRUE(contains(fault.text.detail, "steam switch off"));
    TEST_ASSERT_TRUE(contains(fault.text.detail, "Unplug"));
    TEST_ASSERT_TRUE(contains(fault.text.detail, "Do not restart"));
}

void test_the_alarm_is_shown_before_the_controllers_trip() {
    // Both at once is what 2027-01-01 was: the specific finding, and the one the owner has to acknowledge, wins.
    const boiler_fault::Fault fault = boiler_fault::describe(true, 1, true);
    TEST_ASSERT_TRUE(fault.acknowledgeable);
    TEST_ASSERT_EQUAL_STRING("Heater is not obeying", fault.text.title);
}

void test_an_over_temperature_trip_does_not_tell_the_owner_to_restart() {
    for (const uint8_t reason : {uint8_t{0}, uint8_t{1}}) { // 0: a controller that gives no reason
        const boiler_fault::Fault fault = boiler_fault::describe(true, reason, false);
        TEST_ASSERT_TRUE(fault.present);
        TEST_ASSERT_FALSE(fault.acknowledgeable);
        TEST_ASSERT_EQUAL_STRING("Boiler over temperature", fault.text.title);
        TEST_ASSERT_TRUE(contains(fault.text.detail, "steam switch off"));
        TEST_ASSERT_TRUE(contains(fault.text.detail, "Unplug"));
        TEST_ASSERT_TRUE(contains(fault.text.detail, "Do not restart"));
    }
}

void test_a_sensor_fault_and_an_autotune_stop_have_their_own_words() {
    TEST_ASSERT_EQUAL_STRING("Temperature sensor error", boiler_fault::describe(true, 2, false).text.title);
    TEST_ASSERT_EQUAL_STRING("Autotune stopped: boiler too hot", boiler_fault::describe(true, 3, false).text.title);
    // Neither is a heater that will not go off, so neither sends the owner to the switch.
    TEST_ASSERT_FALSE(contains(boiler_fault::describe(true, 2, false).text.detail, "steam switch"));
}

void test_no_fault_no_words() {
    const boiler_fault::Fault fault = boiler_fault::describe(false, 0, false);
    TEST_ASSERT_FALSE(fault.present);
    TEST_ASSERT_EQUAL_STRING("", fault.text.title);
    TEST_ASSERT_EQUAL_STRING("", fault.text.detail);
    // A trip reason left over with no error held is no fault.
    TEST_ASSERT_FALSE(boiler_fault::describe(false, 1, false).present);
}

void test_the_words_fit_the_round_screen() {
    // The panel wraps the detail at about 40 characters a line and has room for seven lines.
    const boiler_fault::Fault faults[] = {boiler_fault::describe(false, 0, true), boiler_fault::describe(true, 1, false),
                                          boiler_fault::describe(true, 2, false), boiler_fault::describe(true, 3, false)};
    for (const boiler_fault::Fault &fault : faults) {
        TEST_ASSERT_TRUE(std::strlen(fault.text.title) <= 34);
        TEST_ASSERT_TRUE(std::strlen(fault.text.detail) <= 260);
    }
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_record_10_is_found_a_few_seconds_after_the_trip_and_not_before);
    RUN_TEST(test_record_10_first_rise_and_second_rise_both_pass_the_threshold_with_room);
    RUN_TEST(test_record_10_seen_from_ten_seconds_before_the_trip_is_found_on_the_second_rise);
    RUN_TEST(test_the_same_event_at_one_sample_a_second_is_found_in_the_same_seconds);
    RUN_TEST(test_a_warm_up_to_brew_temperature_is_not_found);
    RUN_TEST(test_a_steam_heat_up_from_the_touch_screen_is_not_found);
    RUN_TEST(test_the_coast_after_full_power_is_cut_is_not_found);
    RUN_TEST(test_the_coast_after_24_s_of_steam_is_not_found);
    RUN_TEST(test_a_thermocouple_being_handled_is_not_found);
    RUN_TEST(test_three_shots_are_not_found);
    RUN_TEST(test_brew_temperature_held_is_not_found);
    RUN_TEST(test_the_sensor_stepping_in_standby_is_not_found);
    RUN_TEST(test_record_10_is_found_as_soon_with_samples_that_read_low);
    RUN_TEST(test_a_ramp_is_found_as_soon_with_samples_that_read_low);
    RUN_TEST(test_a_low_sample_earns_nothing_on_the_way_back);
    RUN_TEST(test_a_reading_that_fell_and_came_back_has_not_jumped);
    RUN_TEST(test_steps_of_a_sensor_that_flickers_are_not_found);
    RUN_TEST(test_the_heater_on_in_standby_is_found_within_twenty_seconds);
    RUN_TEST(test_the_heater_on_while_holding_brew_temperature_is_found_within_twenty_five_seconds);
    RUN_TEST(test_a_boiler_that_was_cooling_is_found_later);
    RUN_TEST(test_a_heater_at_part_power_is_found_by_the_long_lag);
    RUN_TEST(test_a_slow_drift_is_not_found);
    RUN_TEST(test_full_power_from_cold_and_its_coast_are_not_found);
    RUN_TEST(test_a_step_of_the_sensor_is_not_found);
    RUN_TEST(test_two_steps_of_the_sensor_are_not_found);
    RUN_TEST(test_three_steps_of_the_sensor_are_not_found);
    RUN_TEST(test_steps_while_the_boiler_really_heats_do_not_hide_it);
    RUN_TEST(test_a_ramp_has_nothing_taken_off);
    RUN_TEST(test_a_boiler_that_heats_faster_than_any_heater_should_is_still_found);
    RUN_TEST(test_a_jump_across_seconds_without_a_reading_is_allowed_their_rise);
    RUN_TEST(test_the_verdict_does_not_depend_on_the_report_rate);
    RUN_TEST(test_a_controller_without_diagnostics_is_never_found);
    RUN_TEST(test_a_bench_board_with_no_thermocouple_is_never_found);
    RUN_TEST(test_failed_reads_and_the_trip_latch_do_not_hide_the_reading);
    RUN_TEST(test_seconds_before_the_first_report_count_as_heater_on);
    RUN_TEST(test_a_display_that_starts_beside_a_heating_boiler_waits_for_its_history);
    RUN_TEST(test_seconds_without_a_report_count_as_heater_on);
    RUN_TEST(test_the_command_of_a_second_is_the_highest_reported_in_it);
    RUN_TEST(test_an_on_fraction_out_of_range_is_clamped_and_one_that_is_no_number_is_on);
    RUN_TEST(test_no_reports_no_evidence);
    RUN_TEST(test_a_long_silence_forgets_the_history);
    RUN_TEST(test_the_uptime_wrapping_forgets_the_history_and_nothing_else);
    RUN_TEST(test_the_alarm_is_raised_once_and_stays);
    RUN_TEST(test_normal_use_raises_no_alarm);
    RUN_TEST(test_the_alarm_cannot_be_acknowledged_while_the_boiler_heats);
    RUN_TEST(test_the_alarm_can_be_acknowledged_after_two_minutes_at_rest);
    RUN_TEST(test_an_acknowledged_alarm_is_raised_again_when_the_heater_disobeys_again);
    RUN_TEST(test_reports_that_stop_end_the_chance_to_acknowledge);
    RUN_TEST(test_a_gap_in_the_reports_pauses_the_two_minutes);
    RUN_TEST(test_a_second_of_failed_reads_pauses_the_two_minutes);
    RUN_TEST(test_a_link_that_stalls_regularly_does_not_keep_the_alarm_up_for_ever);
    RUN_TEST(test_half_the_reports_lost_still_lets_the_alarm_be_acknowledged);
    RUN_TEST(test_a_boiler_that_rose_during_a_gap_starts_the_two_minutes_again);
    RUN_TEST(test_a_silence_longer_than_the_history_starts_the_two_minutes_again);
    RUN_TEST(test_a_silence_that_leaves_no_earlier_reading_to_compare_with_starts_the_two_minutes_again);
    RUN_TEST(test_a_silence_of_a_minute_with_the_boiler_as_it_was_does_not_start_the_two_minutes_again);
    RUN_TEST(test_raising_the_alarm_starts_the_two_minutes_again);
    RUN_TEST(test_an_alarm_restored_at_start_needs_readings_before_it_can_be_acknowledged);
    RUN_TEST(test_an_alarm_with_no_link_can_be_acknowledged_after_two_minutes);
    RUN_TEST(test_an_unchecked_acknowledgement_stays_on_record_until_the_alarm_is_raised_again);
    RUN_TEST(test_a_checked_acknowledgement_leaves_nothing_on_record);
    RUN_TEST(test_an_alarm_beside_a_controller_without_diagnostics_can_be_acknowledged_after_two_minutes);
    RUN_TEST(test_an_alarm_with_the_sensor_in_its_error_state_can_be_acknowledged_after_two_minutes);
    RUN_TEST(test_one_reading_ends_the_blind_acknowledgement);
    RUN_TEST(test_readings_that_return_after_a_long_silence_are_not_blindness);
    RUN_TEST(test_a_short_silence_is_not_blindness);
    RUN_TEST(test_blindness_is_counted_across_the_wrap_and_for_any_length_of_time);
    RUN_TEST(test_record_10_can_never_be_acknowledged_while_it_lasts);
    RUN_TEST(test_the_event_at_one_sample_a_second_can_be_acknowledged_two_minutes_after_the_switch_went_off);
    RUN_TEST(test_the_reasons_an_acknowledgement_is_refused);
    RUN_TEST(test_the_alarm_is_written_when_storage_holds_something_else);
    RUN_TEST(test_an_alarm_restored_at_start_is_not_written_again);
    RUN_TEST(test_a_write_that_failed_is_tried_again_after_five_seconds);
    RUN_TEST(test_the_alarm_is_written_however_long_the_display_has_been_up);
    RUN_TEST(test_a_retry_waits_across_the_wrap_of_the_clock);
    RUN_TEST(test_the_alarm_says_what_happened_and_what_to_do);
    RUN_TEST(test_the_alarm_is_shown_before_the_controllers_trip);
    RUN_TEST(test_an_over_temperature_trip_does_not_tell_the_owner_to_restart);
    RUN_TEST(test_a_sensor_fault_and_an_autotune_stop_have_their_own_words);
    RUN_TEST(test_no_fault_no_words);
    RUN_TEST(test_the_words_fit_the_round_screen);
    return UNITY_END();
}
