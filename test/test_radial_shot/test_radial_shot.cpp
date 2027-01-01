// Unit tests: the shot view's model and picture, down to the pixels (openspec/specs/shot-view/spec.md).
// Host-side, no ESP32/Arduino/LVGL runtime — pio test -e native -f test_radial_shot.

#include <unity.h>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>

#include "display/core/TemperatureMargin.h"
#include "display/ui/default/RadialShotPaint.h"

using namespace radial_shot;

namespace {

constexpr double PI = 3.14159265358979323846;

// A distinct pixel value for every colour, so a test can say which rule coloured a pixel.
Palette distinctPalette() {
    Palette p;
    uint16_t next = 1;
    p.background = next++, p.black = next++, p.text = next++, p.faint = next++, p.hairline = next++, p.separator = next++;
    p.track[TRACK_GAP] = p.background;
    for (int i = TRACK_DONE; i < TRACK_COUNT; i++)
        p.track[i] = next++;
    p.pressure = next++, p.pressureFill = next++, p.pressurePlan = next++, p.pressureInside = next++;
    p.flow = next++, p.flowFill = next++, p.flowPlan = next++, p.flowInside = next++;
    p.coffee = next++, p.cupTop = next++, p.cupEdge = next++;
    p.stopFill = next++, p.stopBorder = next++, p.dotOff = next++;
    return p;
}
const Palette C = distinctPalette();

std::vector<uint16_t> picture(SIZE *SIZE);
std::vector<uint16_t> reference(SIZE *SIZE);
// A Shot is 20 KB and a Face 6 KB: the firmware keeps them in PSRAM, the tests on the heap.
std::unique_ptr<Shot> shotStore(new Shot);
std::unique_ptr<Face> faceStore(new Face), shownStore(new Face);
Shot &shot = *shotStore;
Face &face = *faceStore;

PlanPhase phase(float seconds, Controlled controlled = Controlled::None, float target = 0.0f) {
    PlanPhase planPhase;
    planPhase.durationMs = static_cast<uint32_t>(seconds * 1000.0f);
    planPhase.controlled = controlled;
    planPhase.target = target;
    return planPhase;
}

Plan plan(std::initializer_list<PlanPhase> phases, float targetWeight = 0.0f, float dose = 0.0f) {
    Plan result;
    for (const PlanPhase &p : phases)
        result.phases[result.count++] = p;
    result.targetWeight = targetWeight;
    result.dose = dose;
    return result;
}

// The usual profile of the machine this was built for: one phase at 9 bar.
Plan nineBar(float seconds = 28.0f, float targetWeight = 0.0f, float dose = 0.0f) {
    return plan({phase(seconds, Controlled::Pressure, 9.0f)}, targetWeight, dose);
}

Reading reading(float pressure, float flow, Controlled controlled = Controlled::Pressure, float target = 9.0f) {
    Reading value;
    value.pressure = pressure;
    value.flow = flow;
    value.controlled = controlled;
    value.target = target;
    value.temperature = 93.0f;
    value.temperatureTarget = 93.0f;
    return value;
}

// Records the same reading every 250 ms from `fromMs` up to and including `toMs`.
void hold(uint32_t fromMs, uint32_t toMs, const Reading &value) {
    for (uint32_t ms = fromMs; ms <= toMs; ms += SAMPLE_MS)
        shot.record(ms, value);
}

// The pixel that holds the point `radius` from the centre at the angle of `ms` on a ring that spans `spanMs`. Its
// centre is within 0.71 px of that point, which from the flow band outward is inside the slot.
uint16_t at(const std::vector<uint16_t> &buffer, double ms, double spanMs, double radius) {
    const double angle = (210.0 + 300.0 * ms / spanMs) * PI / 180.0;
    const int x = static_cast<int>(std::floor(239.5 + radius * std::sin(angle) + 0.5));
    const int y = static_cast<int>(std::floor(239.5 - radius * std::cos(angle) + 0.5));
    return buffer[y * SIZE + x];
}

// The middle of ring slot `k`, as a time on a ring that spans `spanMs`.
double slotMs(int k, double spanMs) { return (k + 0.5) * spanMs / RING_SLOTS; }

// The colours met along slot `k`'s middle from radius `from` to `to`, each once, in order.
std::vector<uint16_t> ray(int k, double from, double to) {
    std::vector<uint16_t> colours;
    for (double radius = from; radius <= to; radius += 0.25) {
        const uint16_t colour = at(picture, slotMs(k, 1000.0), 1000.0, radius);
        if (colours.empty() || colours.back() != colour)
            colours.push_back(colour);
    }
    return colours;
}

void assertRay(std::initializer_list<uint16_t> want, const std::vector<uint16_t> &got) {
    const std::vector<uint16_t> expected(want);
    TEST_ASSERT_EQUAL_MESSAGE(expected.size(), got.size(), "the number of colours along the ray");
    TEST_ASSERT_EQUAL_UINT16_ARRAY(expected.data(), got.data(), expected.size());
}

void paintFace(View view) {
    describe(shot, view, face);
    paintAll(picture.data(), face, C);
}

int count(const std::vector<uint16_t> &buffer, uint16_t colour) {
    int found = 0;
    for (const uint16_t pixel : buffer)
        found += pixel == colour;
    return found;
}

Readout readout(View view = View::Dial) {
    Readout out;
    shot.read(view, out);
    return out;
}

} // namespace

void setUp() {}
void tearDown() {}

// ---- the margin and the temperature colour ----------------------------------------------------------------------

void test_margin_is_two_degrees_or_two_per_cent() {
    TEST_ASSERT_EQUAL_FLOAT(2.0f, temperature_margin::of(93.0f));
    TEST_ASSERT_EQUAL_FLOAT(2.0f, temperature_margin::of(100.0f));
    TEST_ASSERT_EQUAL_FLOAT(3.0f, temperature_margin::of(150.0f));
    TEST_ASSERT_EQUAL_FLOAT(2.0f, temperature_margin::of(0.0f));
}

void test_temperature_is_judged_on_whole_degrees_cut_down() {
    TEST_ASSERT_EQUAL(91, wholeDegrees(91.9f));
    TEST_ASSERT_TRUE(judgeTemperature(91, 93) == TempState::InRange);
    TEST_ASSERT_TRUE(judgeTemperature(90, 93) == TempState::Low);
    TEST_ASSERT_TRUE(judgeTemperature(95, 93) == TempState::InRange);
    TEST_ASSERT_TRUE(judgeTemperature(96, 93) == TempState::High);
    TEST_ASSERT_TRUE(judgeTemperature(147, 150) == TempState::InRange); // 2 % of 150 is 3
    TEST_ASSERT_TRUE(judgeTemperature(146, 150) == TempState::Low);
}

void test_temperature_is_unknown_until_a_reading_arrives() {
    Temperature t;
    t.sample(0, 0.0f, 93.0f);
    TEST_ASSERT_FALSE(t.known());
    TEST_ASSERT_FALSE(t.hasWorst());
    t.sample(250, 91.2f, 93.0f);
    TEST_ASSERT_TRUE(t.known());
    TEST_ASSERT_EQUAL(91, t.now().shown);
    TEST_ASSERT_TRUE(t.now().state == TempState::InRange);
}

void test_the_first_reading_is_coloured_at_once() {
    Temperature t;
    t.sample(0, 85.0f, 93.0f);
    TEST_ASSERT_TRUE(t.now().state == TempState::Low);
}

void test_a_reading_without_a_target_shows_and_is_not_judged() {
    Temperature t;
    t.sample(0, 85.0f, 0.0f);
    TEST_ASSERT_TRUE(t.known());
    TEST_ASSERT_EQUAL(85, t.now().shown);
    TEST_ASSERT_TRUE(t.now().state == TempState::InRange);
    TEST_ASSERT_FALSE(t.hasWorst());
}

void test_a_new_colour_shows_after_one_second() {
    Temperature t;
    t.sample(0, 92.0f, 93.0f);
    for (int i = 1; i <= 3; i++) {
        t.sample(i * 250, 90.5f, 93.0f);
        TEST_ASSERT_TRUE(t.now().state == TempState::InRange);
        TEST_ASSERT_EQUAL(90, t.now().shown); // the number moves at once; only its colour waits
    }
    t.sample(1000, 90.5f, 93.0f);
    TEST_ASSERT_TRUE(t.now().state == TempState::Low);
}

void test_a_blip_does_not_change_the_colour() {
    Temperature t;
    t.sample(0, 91.0f, 93.0f);
    for (int i = 1; i <= 12; i++) {
        t.sample(i * 250, i % 4 == 0 ? 91.0f : 90.0f, 93.0f); // three low samples, then one in range, again and again
        TEST_ASSERT_TRUE(t.now().state == TempState::InRange);
    }
}

void test_too_hot_is_red_after_one_second() {
    Temperature t;
    t.sample(0, 93.0f, 93.0f);
    for (int i = 1; i <= 4; i++)
        t.sample(i * 250, 96.0f, 93.0f);
    TEST_ASSERT_TRUE(t.now().state == TempState::High);
}

void test_a_change_of_target_holds_the_colour() {
    Temperature t;
    t.sample(0, 90.0f, 90.0f);
    uint32_t ms = 250;
    for (; ms < 6250; ms += 250) { // the target went up 3 degrees: 6 s to arrive
        t.sample(ms, 90.0f, 93.0f);
        TEST_ASSERT_TRUE(t.now().state == TempState::InRange);
    }
    for (; ms < 7000; ms += 250) { // the wait is over: the rule applies, and a new colour takes its second
        t.sample(ms, 90.0f, 93.0f);
        TEST_ASSERT_TRUE(t.now().state == TempState::InRange);
    }
    t.sample(ms, 90.0f, 93.0f);
    TEST_ASSERT_TRUE(t.now().state == TempState::Low);
}

void test_the_wait_ends_when_the_boiler_arrives() {
    Temperature t;
    t.sample(0, 90.0f, 90.0f);
    for (uint32_t ms = 250; ms < 2000; ms += 250)
        t.sample(ms, 90.0f, 93.0f);
    t.sample(2000, 91.0f, 93.0f); // in range of the new target: judged from here on
    TEST_ASSERT_TRUE(t.now().state == TempState::InRange);
    for (uint32_t ms = 2250; ms <= 3000; ms += 250)
        t.sample(ms, 90.0f, 93.0f);
    TEST_ASSERT_TRUE(t.now().state == TempState::Low); // one second low, with no wait to hold it
}

void test_the_wait_is_never_longer_than_thirty_seconds() {
    Temperature t;
    t.sample(0, 90.0f, 90.0f);
    uint32_t ms = 250;
    for (; ms < 30250; ms += 250) { // 25 degrees would be 50 s
        t.sample(ms, 90.0f, 115.0f);
        TEST_ASSERT_TRUE(t.now().state == TempState::InRange);
    }
    for (; ms <= 31000; ms += 250)
        t.sample(ms, 90.0f, 115.0f);
    TEST_ASSERT_TRUE(t.now().state == TempState::Low);
}

void test_a_falling_target_is_given_time_too() {
    Temperature t;
    t.sample(0, 96.0f, 96.0f);
    for (uint32_t ms = 250; ms < 8000; ms += 250) { // 4 degrees down: 8 s
        t.sample(ms, 96.0f, 92.0f);
        TEST_ASSERT_TRUE(t.now().state == TempState::InRange);
    }
}

void test_readings_during_the_wait_are_not_the_shots_lowest() {
    Temperature t;
    t.sample(0, 90.0f, 90.0f);
    for (uint32_t ms = 250; ms <= 4000; ms += 250)
        t.sample(ms, 90.0f + ms / 2000.0f, 100.0f); // climbing towards a target 10 degrees up
    TEST_ASSERT_EQUAL(90, t.worst().shown);         // the only reading judged: the one before the change
    TEST_ASSERT_TRUE(t.worst().state == TempState::InRange);
}

void test_a_finished_shot_keeps_its_lowest_reading() {
    Temperature t;
    const float readings[] = {94.4f, 92.0f, 88.0f, 80.5f, 84.0f, 88.7f};
    uint32_t ms = 0;
    for (const float r : readings)
        t.sample(ms += 250, r, 93.0f);
    TEST_ASSERT_TRUE(t.hasWorst());
    TEST_ASSERT_FALSE(t.worstIsHighest());
    TEST_ASSERT_EQUAL(80, t.worst().shown);
    TEST_ASSERT_TRUE(t.worst().state == TempState::Low);
}

void test_a_shot_that_ran_hot_keeps_its_highest_reading() {
    Temperature t;
    const float readings[] = {93.0f, 92.0f, 99.0f, 97.0f};
    uint32_t ms = 0;
    for (const float r : readings)
        t.sample(ms += 250, r, 93.0f);
    TEST_ASSERT_TRUE(t.worstIsHighest());
    TEST_ASSERT_EQUAL(99, t.worst().shown);
    TEST_ASSERT_TRUE(t.worst().state == TempState::High);
}

void test_hot_within_the_margin_is_not_the_worst() {
    Temperature t;
    t.sample(0, 95.0f, 93.0f); // two over: in range
    t.sample(250, 92.0f, 93.0f);
    TEST_ASSERT_FALSE(t.worstIsHighest());
    TEST_ASSERT_EQUAL(92, t.worst().shown);
}

// ---- the value scale --------------------------------------------------------------------------------------------

void test_scale_steps() {
    TEST_ASSERT_EQUAL(4, scaleTopFor(0.1f));
    TEST_ASSERT_EQUAL(4, scaleTopFor(4.0f));
    TEST_ASSERT_EQUAL(8, scaleTopFor(4.01f));
    TEST_ASSERT_EQUAL(12, scaleTopFor(9.9f));
    TEST_ASSERT_EQUAL(16, scaleTopFor(12.5f));
    TEST_ASSERT_EQUAL(16, scaleTopFor(40.0f));
}

void test_scale_starts_from_the_plans_highest_target() {
    shot.start(nineBar());
    TEST_ASSERT_EQUAL(12, shot.top()); // 9 bar and a tenth more
    shot.start(plan({phase(8, Controlled::Flow, 3.0f), phase(37, Controlled::Flow, 2.5f)}));
    TEST_ASSERT_EQUAL(4, shot.top());
    shot.start(plan({phase(10, Controlled::Pressure, 7.5f)}));
    TEST_ASSERT_EQUAL(12, shot.top()); // 8.25 does not fit 8
    shot.start(plan({phase(10)}));
    TEST_ASSERT_EQUAL(4, shot.top()); // nothing planned
}

void test_scale_grows_when_a_reading_passes_the_top_and_never_shrinks() {
    shot.start(plan({phase(45, Controlled::Flow, 2.5f)}));
    hold(0, 30000, reading(2.6f, 2.5f, Controlled::Flow, 2.5f));
    TEST_ASSERT_EQUAL(4, shot.top());
    shot.record(30250, reading(4.0f, 2.5f, Controlled::Flow, 2.5f)); // at the top is not past it
    TEST_ASSERT_EQUAL(4, shot.top());
    shot.record(30500, reading(6.8f, 2.5f, Controlled::Flow, 2.5f));
    TEST_ASSERT_EQUAL(8, shot.top());
    TEST_ASSERT_EQUAL(4, shot.topBefore());
    hold(30750, 40000, reading(1.0f, 1.0f, Controlled::Flow, 2.5f));
    TEST_ASSERT_EQUAL(8, shot.top());
}

void test_a_reading_above_every_step_stays_at_sixteen() {
    shot.start(nineBar());
    shot.record(1000, reading(0.0f, 17.0f));
    TEST_ASSERT_EQUAL(16, shot.top());
    shot.record(1250, reading(0.0f, 30.0f));
    TEST_ASSERT_EQUAL(16, shot.top());
    TEST_ASSERT_EQUAL(12, shot.topBefore()); // the second reading changed nothing
}

void test_the_screen_says_the_scale_grew_for_two_seconds() {
    shot.start(plan({phase(45, Controlled::Flow, 2.5f)}));
    hold(0, 30000, reading(2.6f, 2.5f, Controlled::Flow, 2.5f));
    TEST_ASSERT_FALSE(shot.scaleSaid());
    TEST_ASSERT_EQUAL_STRING("", readout().note);
    shot.record(30250, reading(6.8f, 2.5f, Controlled::Flow, 2.5f));
    TEST_ASSERT_TRUE(shot.scaleSaid());
    TEST_ASSERT_EQUAL_STRING("Scale now 0-8", readout().note);
    TEST_ASSERT_TRUE(readout().noteTone == Tone::Soft);
    TEST_ASSERT_TRUE(readout().scaleSaid);
    TEST_ASSERT_EQUAL_STRING("8", readout().scaleTop);
    TEST_ASSERT_EQUAL_STRING("", readout(View::Glance).note); // the glance view has no scale to speak of
    shot.record(32000, reading(6.8f, 2.5f, Controlled::Flow, 2.5f));
    TEST_ASSERT_TRUE(shot.scaleSaid());
    shot.record(32250, reading(6.8f, 2.5f, Controlled::Flow, 2.5f));
    TEST_ASSERT_FALSE(shot.scaleSaid());
    TEST_ASSERT_EQUAL_STRING("", readout().note);
}

void test_the_wipe_takes_three_quarters_of_a_second() {
    shot.start(plan({phase(45, Controlled::Flow, 2.5f)}));
    hold(0, 30000, reading(2.6f, 2.5f, Controlled::Flow, 2.5f));
    TEST_ASSERT_EQUAL_UINT32(1000, shot.wipePermille());
    shot.record(30200, reading(6.8f, 2.5f, Controlled::Flow, 2.5f));
    TEST_ASSERT_EQUAL_UINT32(0, shot.wipePermille());
    shot.record(30500, reading(6.8f, 2.5f, Controlled::Flow, 2.5f));
    TEST_ASSERT_EQUAL_UINT32(400, shot.wipePermille());
    shot.record(30950, reading(6.8f, 2.5f, Controlled::Flow, 2.5f));
    TEST_ASSERT_EQUAL_UINT32(1000, shot.wipePermille());
}

void test_growth_in_the_first_half_second_is_not_announced() {
    shot.start(plan({phase(20, Controlled::Flow, 2.5f)}));
    shot.record(250, reading(0.0f, 6.0f, Controlled::Flow, 2.5f));
    TEST_ASSERT_EQUAL(8, shot.top());
    TEST_ASSERT_FALSE(shot.scaleSaid());
    TEST_ASSERT_EQUAL_UINT32(1000, shot.wipePermille());
}

// ---- the ring's span and the samples ----------------------------------------------------------------------------

void test_the_ring_spans_the_profiles_time() {
    shot.start(nineBar(28.0f));
    TEST_ASSERT_EQUAL_UINT32(28000, shot.spanMs());
    shot.start(plan({phase(10), phase(30), phase(6), phase(22), phase(30)}));
    TEST_ASSERT_EQUAL_UINT32(98000, shot.spanMs());
    shot.start(nineBar(4.0f));
    TEST_ASSERT_EQUAL_UINT32(10000, shot.spanMs()); // never under 10 s
    shot.start(nineBar(900.0f));
    TEST_ASSERT_EQUAL_UINT32(600000, shot.spanMs()); // never over ten minutes
}

void test_a_shot_that_outruns_its_profile_adds_ten_seconds_at_a_time() {
    shot.start(nineBar(28.0f));
    hold(0, 29000, reading(9.0f, 2.0f));
    TEST_ASSERT_EQUAL_UINT32(28000, shot.spanMs()); // a second over is allowed
    shot.record(29500, reading(9.0f, 2.0f));
    TEST_ASSERT_EQUAL_UINT32(30000, shot.spanMs());
    hold(29750, 31000, reading(9.0f, 2.0f));
    TEST_ASSERT_EQUAL_UINT32(30000, shot.spanMs());
    shot.record(31250, reading(9.0f, 2.0f));
    TEST_ASSERT_EQUAL_UINT32(40000, shot.spanMs());
}

void test_a_shot_that_ends_early_keeps_its_span() {
    shot.start(nineBar(40.0f));
    hold(0, 27000, reading(9.0f, 2.0f));
    shot.finish(27000, Exit::TargetReached);
    TEST_ASSERT_EQUAL_UINT32(40000, shot.spanMs());
    TEST_ASSERT_EQUAL_UINT32(27000, shot.pictureMs());
}

void test_a_late_pass_fills_the_samples_it_missed() {
    shot.start(nineBar());
    shot.record(0, reading(1.0f, 1.0f));
    shot.record(2600, reading(5.0f, 3.0f)); // an idle display renders every 2.5 s
    TEST_ASSERT_EQUAL(11, shot.samples());
    TEST_ASSERT_EQUAL_UINT16(100, shot.sample(0).pressure);
    for (int i = 1; i <= 10; i++)
        TEST_ASSERT_EQUAL_UINT16(500, shot.sample(i).pressure);
}

void test_a_sample_is_the_latest_reading_of_its_quarter_second() {
    shot.start(nineBar());
    shot.record(1000, reading(1.0f, 1.0f));
    shot.record(1100, reading(2.0f, 1.5f));
    shot.record(1200, reading(3.0f, 2.5f));
    TEST_ASSERT_EQUAL(5, shot.samples());
    TEST_ASSERT_EQUAL_UINT16(300, shot.sample(4).pressure);
    TEST_ASSERT_EQUAL_UINT16(250, shot.sample(4).flow);
    TEST_ASSERT_EQUAL_UINT16(900, shot.sample(4).target);
}

void test_the_picture_stops_at_ten_minutes_and_the_numbers_go_on() {
    shot.start(nineBar(28.0f));
    for (uint32_t ms = 0; ms <= 601000; ms += 500)
        shot.record(ms, reading(9.0f, 2.0f));
    TEST_ASSERT_EQUAL(MAX_SAMPLES, shot.samples());
    TEST_ASSERT_EQUAL_UINT32(600000, shot.spanMs());
    TEST_ASSERT_EQUAL_UINT32(600000, shot.pictureMs());
    TEST_ASSERT_EQUAL_UINT32(601000, shot.nowMs());
    TEST_ASSERT_EQUAL_STRING("601", readout().hero);
    describe(shot, View::Dial, face); // and describing it reads no sample past the last
    TEST_ASSERT_TRUE(face.slots[RING_SLOTS - 1].flags & SLOT_HAND);
}

void test_past_ten_minutes_the_temperature_and_the_averages_go_on() {
    shot.start(nineBar(28.0f));
    for (uint32_t ms = 0; ms <= 601000; ms += 250)
        shot.record(ms, reading(9.0f, 2.0f));
    TEST_ASSERT_TRUE(readout().temperatureTone == Tone::TempInRange);
    Reading cold = reading(9.0f, 8.0f);
    cold.temperature = 85.4f;
    for (uint32_t ms = 601250; ms <= 1202000; ms += 250)
        shot.record(ms, cold);
    TEST_ASSERT_EQUAL(MAX_SAMPLES, shot.samples());
    TEST_ASSERT_EQUAL_STRING("85", readout().temperature);
    TEST_ASSERT_TRUE(readout().temperatureTone == Tone::TempLow);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 5.0f, shot.averageFlow()); // half the shot at 2 ml/s, half at 8
    shot.finish(1202000, Exit::Stopped);
    TEST_ASSERT_EQUAL_STRING("85", readout().temperature);
    TEST_ASSERT_EQUAL_STRING("\xC2\xB0"
                             "C lowest",
                             readout().temperatureUnit);
}

void test_a_scale_that_grows_near_ten_minutes_is_said_for_two_seconds() {
    const Reading steady = reading(2.6f, 2.5f, Controlled::Flow, 2.5f);
    const Reading tighter = reading(6.8f, 2.5f, Controlled::Flow, 2.5f);
    shot.start(plan({phase(45, Controlled::Flow, 2.5f)})); // top 4
    for (uint32_t ms = 0; ms <= 599000; ms += 250)
        shot.record(ms, steady);
    shot.record(599250, tighter); // the picture stops at 600 s; the clock does not
    TEST_ASSERT_EQUAL(8, shot.top());
    TEST_ASSERT_TRUE(shot.scaleSaid());
    for (uint32_t ms = 599500; ms <= 601000; ms += 250)
        shot.record(ms, tighter);
    TEST_ASSERT_TRUE(shot.scaleSaid());
    TEST_ASSERT_EQUAL_UINT32(1000, shot.wipePermille());
    shot.record(601250, tighter);
    TEST_ASSERT_FALSE(shot.scaleSaid());
    TEST_ASSERT_EQUAL_STRING("", readout().note);
    shot.record(700000, reading(13.0f, 2.5f, Controlled::Flow, 2.5f)); // past it growth is said too: the bands change
    TEST_ASSERT_EQUAL(16, shot.top());
    TEST_ASSERT_TRUE(shot.scaleSaid());
    shot.record(702000, tighter);
    TEST_ASSERT_FALSE(shot.scaleSaid());
}

void test_nothing_is_recorded_after_the_finish() {
    shot.start(nineBar());
    hold(0, 5000, reading(9.0f, 2.0f));
    shot.finish(5000, Exit::Stopped);
    shot.record(9000, reading(1.0f, 1.0f));
    TEST_ASSERT_EQUAL(21, shot.samples());
    TEST_ASSERT_EQUAL_UINT32(5000, shot.nowMs());
    TEST_ASSERT_FALSE(shot.running());
}

void test_a_new_shot_keeps_nothing_of_the_last() {
    shot.start(plan({phase(45, Controlled::Flow, 2.5f)}, 36.0f, 18.0f));
    Reading r = reading(6.8f, 2.5f, Controlled::Flow, 2.5f);
    r.scale = true;
    r.weight = 20.0f;
    r.temperature = 80.0f;
    hold(0, 50000, r);
    shot.finish(50000, Exit::Safety);
    shot.start(nineBar());
    TEST_ASSERT_TRUE(shot.running());
    TEST_ASSERT_EQUAL(0, shot.samples());
    TEST_ASSERT_EQUAL_UINT32(28000, shot.spanMs());
    TEST_ASSERT_EQUAL(12, shot.top());
    TEST_ASSERT_FALSE(shot.scaleSaid());
    TEST_ASSERT_FALSE(shot.hasWeight());
    TEST_ASSERT_EQUAL_FLOAT(0.0f, shot.peakPressure());
    TEST_ASSERT_FALSE(shot.temperature().known());
    TEST_ASSERT_EQUAL_STRING("", readout().temperature);
}

// ---- the plan ---------------------------------------------------------------------------------------------------

void test_later_phases_follow_the_real_start_of_the_current_one() {
    shot.start(
        plan({phase(10, Controlled::Flow, 4.0f), phase(30, Controlled::Pressure, 0.0f), phase(6, Controlled::Pressure, 9.0f)}));
    TEST_ASSERT_EQUAL_UINT32(10000, shot.phase(1).startMs);
    TEST_ASSERT_EQUAL_UINT32(40000, shot.phase(2).startMs);
    TEST_ASSERT_EQUAL_UINT32(46000, shot.planEndMs());
    hold(0, 7000, reading(1.0f, 4.0f, Controlled::Flow, 4.0f));
    shot.phaseChanged(1, 7000); // pre-infusion ended three seconds early
    TEST_ASSERT_EQUAL_UINT32(7000, shot.phase(1).startMs);
    TEST_ASSERT_TRUE(shot.phase(1).begun);
    TEST_ASSERT_FALSE(shot.phase(2).begun);
    TEST_ASSERT_EQUAL_UINT32(37000, shot.phase(2).startMs);
    TEST_ASSERT_EQUAL_UINT32(43000, shot.planEndMs());
    TEST_ASSERT_EQUAL(0, static_cast<int>(shot.phaseAt(6999)));
    TEST_ASSERT_EQUAL(1, static_cast<int>(shot.phaseAt(7000)));
    TEST_ASSERT_EQUAL(2, static_cast<int>(shot.phaseAt(40000)));
}

void test_a_phase_that_overruns_pushes_the_later_ones() {
    shot.start(plan({phase(10, Controlled::Flow, 4.0f), phase(20, Controlled::Pressure, 9.0f)}));
    hold(0, 12000, reading(1.0f, 4.0f, Controlled::Flow, 4.0f)); // a weight target the phase is still waiting for
    TEST_ASSERT_EQUAL_UINT32(12000, shot.phase(1).startMs);
    TEST_ASSERT_EQUAL_UINT32(32000, shot.planEndMs());
}

void test_the_plan_ahead_is_each_phases_target() {
    shot.start(plan({phase(10, Controlled::Flow, 4.0f), phase(20, Controlled::Pressure, 9.0f)}));
    hold(0, 2000, reading(0.5f, 1.0f, Controlled::Flow, 1.3f)); // the controller is still easing towards 4
    Controlled controlled;
    TEST_ASSERT_EQUAL_FLOAT(4.0f, shot.plannedTarget(5000, controlled)); // the phase's target, not the eased one
    TEST_ASSERT_TRUE(controlled == Controlled::Flow);
    TEST_ASSERT_EQUAL_FLOAT(9.0f, shot.plannedTarget(15000, controlled));
    TEST_ASSERT_TRUE(controlled == Controlled::Pressure);
}

void test_a_phase_that_takes_its_target_from_a_reading_plans_what_is_applied() {
    shot.start(plan({phase(10, Controlled::Pressure, 9.0f), phase(20, Controlled::Pressure, -1.0f)}));
    hold(0, 4000, reading(9.0f, 2.0f));
    Controlled controlled;
    TEST_ASSERT_EQUAL_FLOAT(0.0f, shot.plannedTarget(15000, controlled)); // not known until it starts
    TEST_ASSERT_TRUE(controlled == Controlled::None);
    shot.phaseChanged(1, 4000);
    shot.record(4250, reading(8.6f, 2.0f, Controlled::Pressure, 8.6f));
    TEST_ASSERT_EQUAL_FLOAT(8.6f, shot.plannedTarget(15000, controlled));
    TEST_ASSERT_TRUE(controlled == Controlled::Pressure);
}

void test_phases_past_the_sixteenth_are_the_sixteenth() {
    Plan many;
    for (size_t i = 0; i < MAX_PLAN_PHASES; i++)
        many.phases[many.count++] = phase(2, Controlled::Pressure, 6.0f);
    many.count = 40; // a profile with more phases than the plan holds
    shot.start(many);
    TEST_ASSERT_EQUAL(16, static_cast<int>(shot.phaseCount()));
    hold(0, 1000, reading(6.0f, 2.0f));
    shot.phaseChanged(25, 1000);
    TEST_ASSERT_EQUAL(15, static_cast<int>(shot.currentPhase()));
}

// ---- peak, average and weight -----------------------------------------------------------------------------------

void test_peak_and_the_average_flow_under_pressure() {
    shot.start(nineBar());
    hold(0, 4750, reading(0.5f, 10.0f)); // the fill: 20 samples with no pressure
    hold(5000, 9750, reading(9.2f, 4.0f));
    hold(10000, 14750, reading(9.0f, 2.0f));
    TEST_ASSERT_EQUAL_FLOAT(9.2f, shot.peakPressure());
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 3.0f, shot.averageFlow()); // the fill is left out
}

void test_average_flow_of_a_shot_that_never_built_pressure() {
    shot.start(nineBar());
    hold(0, 9750, reading(0.1f, 10.0f));
    hold(10000, 19750, reading(0.0f, 11.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 10.5f, shot.averageFlow());
}

void test_averages_count_each_quarter_second_once() {
    shot.start(nineBar());
    for (uint32_t ms = 0; ms < 5000; ms += 50) // a pass every 50 ms
        shot.record(ms, reading(9.0f, ms % 250 == 0 ? 2.0f : 50.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 2.0f, shot.averageFlow());
}

void test_weight_shows_only_with_a_scale() {
    shot.start(nineBar(40.0f, 36.0f, 18.0f));
    Reading r = reading(9.0f, 2.0f);
    r.weight = 21.6f; // an estimate from pump flow: no scale
    hold(0, 20000, r);
    TEST_ASSERT_FALSE(shot.hasWeight());
    TEST_ASSERT_FALSE(shot.endsOnWeight());
    TEST_ASSERT_EQUAL_UINT32(0, shot.weightPermille());
    TEST_ASSERT_EQUAL_STRING("20", readout().hero);
    TEST_ASSERT_EQUAL_STRING("s", readout().heroUnit);
}

void test_the_fill_is_full_at_the_target_weight() {
    shot.start(nineBar(40.0f, 36.0f, 18.0f));
    Reading r = reading(9.0f, 2.0f);
    r.scale = true;
    r.weight = 18.0f;
    hold(0, 15000, r);
    TEST_ASSERT_TRUE(shot.endsOnWeight());
    TEST_ASSERT_EQUAL_UINT32(500, shot.weightPermille());
    r.weight = 36.0f;
    shot.record(25000, r);
    TEST_ASSERT_EQUAL_UINT32(1000, shot.weightPermille());
    r.weight = 39.0f;
    shot.record(26000, r);
    TEST_ASSERT_EQUAL_UINT32(1000, shot.weightPermille());
    r.weight = -0.4f; // a scale that drifts under zero
    shot.record(27000, r);
    TEST_ASSERT_EQUAL_UINT32(0, shot.weightPermille());
}

void test_a_scale_without_a_weight_target_has_a_number_and_no_fill() {
    shot.start(nineBar(28.0f));
    Reading r = reading(9.0f, 2.0f);
    r.scale = true;
    r.weight = 21.6f;
    hold(0, 15000, r);
    TEST_ASSERT_TRUE(shot.hasWeight());
    TEST_ASSERT_FALSE(shot.endsOnWeight());
    TEST_ASSERT_EQUAL_UINT32(0, shot.weightPermille());
    const Readout out = readout();
    TEST_ASSERT_EQUAL_STRING("21.6", out.hero);
    TEST_ASSERT_TRUE(out.heroTone == Tone::Text);
    TEST_ASSERT_EQUAL_STRING("", out.sub);
}

void test_the_weight_follows_the_scale_after_the_pump_stops() {
    shot.start(nineBar(40.0f, 36.0f, 18.0f));
    Reading r = reading(9.0f, 2.0f);
    r.scale = true;
    r.weight = 33.5f;
    hold(0, 27000, r);
    shot.weigh(99.0f); // only a finished shot is weighed this way
    TEST_ASSERT_EQUAL_STRING("33.5", readout().hero);
    shot.finish(27300, Exit::TargetReached);
    shot.weigh(36.6f); // the drips
    TEST_ASSERT_EQUAL_STRING("36.6", readout().hero);
    TEST_ASSERT_EQUAL_UINT32(1000, shot.weightPermille());
}

void test_a_shot_without_a_scale_is_not_weighed_afterwards() {
    shot.start(nineBar());
    hold(0, 20000, reading(9.0f, 2.0f));
    shot.finish(20000, Exit::Finished);
    shot.weigh(30.0f);
    TEST_ASSERT_FALSE(shot.hasWeight());
    TEST_ASSERT_EQUAL_STRING("20.0", readout().hero);
}

// ---- the numbers and the words ----------------------------------------------------------------------------------

void test_text_writer() {
    char small[5];
    text::Writer(small).tenths(9.04f);
    TEST_ASSERT_EQUAL_STRING("9.0", small);
    text::Writer(small).tenths(12.46f);
    TEST_ASSERT_EQUAL_STRING("12.5", small);
    text::Writer(small).tenths(-3.0f);
    TEST_ASSERT_EQUAL_STRING("0.0", small);
    text::Writer(small).tenths(12345.0f);
    TEST_ASSERT_EQUAL_STRING("999.", small); // cut, never past the buffer
    text::Writer(small).trimmed(9.0f);
    TEST_ASSERT_EQUAL_STRING("9", small);
    text::Writer(small).trimmed(2.5f);
    TEST_ASSERT_EQUAL_STRING("2.5", small);
    text::Writer(small).whole(0);
    TEST_ASSERT_EQUAL_STRING("0", small);
    text::Writer(small).put("abcdefgh");
    TEST_ASSERT_EQUAL_STRING("abcd", small);
    struct {
        char text[5];
        char guard;
    } guarded = {"", '!'};
    text::Writer(guarded.text).whole(1234567);
    TEST_ASSERT_EQUAL_STRING("1234", guarded.text);
    TEST_ASSERT_EQUAL('!', guarded.guard);
}

void test_the_centre_without_a_scale() {
    shot.start(nineBar(28.0f));
    hold(0, 20250, reading(9.04f, 4.46f));
    shot.record(20400, reading(9.04f, 4.46f));
    const Readout out = readout();
    TEST_ASSERT_EQUAL_STRING("", out.note);
    TEST_ASSERT_EQUAL_STRING("20", out.hero);
    TEST_ASSERT_EQUAL_STRING("s", out.heroUnit);
    TEST_ASSERT_TRUE(out.heroTone == Tone::Text);
    TEST_ASSERT_EQUAL_STRING("of 28 s", out.sub);
    TEST_ASSERT_FALSE(out.subStrong);
    TEST_ASSERT_EQUAL(2, out.columns);
    TEST_ASSERT_EQUAL_STRING("9.0", out.column[0].value);
    TEST_ASSERT_EQUAL_STRING("of 9 bar", out.column[0].caption);
    TEST_ASSERT_TRUE(out.column[0].tone == Tone::Pressure);
    TEST_ASSERT_EQUAL_STRING("4.5", out.column[1].value);
    TEST_ASSERT_EQUAL_STRING("ml/s", out.column[1].caption);
    TEST_ASSERT_TRUE(out.column[1].tone == Tone::Flow);
    TEST_ASSERT_EQUAL_STRING("93", out.temperature);
    TEST_ASSERT_EQUAL_STRING("\xC2\xB0"
                             "C",
                             out.temperatureUnit);
    TEST_ASSERT_TRUE(out.temperatureTone == Tone::TempInRange);
    TEST_ASSERT_EQUAL_STRING("12", out.scaleTop);
    TEST_ASSERT_FALSE(out.scaleSaid);
}

void test_the_centre_with_a_scale() {
    shot.start(nineBar(40.0f, 36.0f, 18.0f));
    Reading r = reading(9.0f, 5.6f);
    r.scale = true;
    r.weight = 21.6f;
    hold(0, 20000, r);
    const Readout out = readout();
    TEST_ASSERT_EQUAL_STRING("21.6", out.hero);
    TEST_ASSERT_EQUAL_STRING("g", out.heroUnit);
    TEST_ASSERT_TRUE(out.heroTone == Tone::Weight);
    TEST_ASSERT_EQUAL_STRING("of 36 g", out.sub);
    TEST_ASSERT_EQUAL(3, out.columns);
    TEST_ASSERT_EQUAL_STRING("20", out.column[0].value);
    TEST_ASSERT_EQUAL_STRING("of 40 s", out.column[0].caption);
    TEST_ASSERT_TRUE(out.column[0].tone == Tone::Text);
    TEST_ASSERT_EQUAL_STRING("9.0", out.column[1].value);
    TEST_ASSERT_EQUAL_STRING("5.6", out.column[2].value);
}

void test_a_flow_phase_captions_the_flow() {
    shot.start(plan({phase(45, Controlled::Flow, 2.5f)}));
    hold(0, 10000, reading(2.6f, 2.5f, Controlled::Flow, 2.5f));
    const Readout out = readout();
    TEST_ASSERT_EQUAL_STRING("bar", out.column[0].caption);
    TEST_ASSERT_EQUAL_STRING("of 2.5 ml/s", out.column[1].caption);
}

void test_a_pump_by_power_has_plain_captions() {
    shot.start(plan({phase(20)}));
    hold(0, 10000, reading(3.0f, 2.0f, Controlled::None, 0.0f));
    const Readout out = readout();
    TEST_ASSERT_EQUAL_STRING("bar", out.column[0].caption);
    TEST_ASSERT_EQUAL_STRING("ml/s", out.column[1].caption);
    TEST_ASSERT_EQUAL_UINT16(0, shot.sample(10).target);
}

void test_the_ring_that_grew_is_in_the_caption() {
    shot.start(nineBar(28.0f));
    hold(0, 33000, reading(9.0f, 2.0f));
    TEST_ASSERT_EQUAL_STRING("of 40 s", readout().sub);
}

void test_no_pressure_is_said_after_eight_seconds() {
    shot.start(nineBar(28.0f));
    hold(0, 5000, reading(0.3f, 10.0f));
    TEST_ASSERT_EQUAL_STRING("", readout().note); // the first seconds
    hold(5250, 8000, reading(0.1f, 10.8f));
    Readout out = readout();
    TEST_ASSERT_EQUAL_STRING("No pressure", out.note);
    TEST_ASSERT_TRUE(out.noteTone == Tone::Warn);
    TEST_ASSERT_EQUAL_STRING("No pressure", readout(View::Glance).note);
    shot.record(8250, reading(3.0f, 8.0f));
    TEST_ASSERT_EQUAL_STRING("Low pressure", readout().note); // under half of 9
    shot.record(8500, reading(4.5f, 6.0f));
    TEST_ASSERT_EQUAL_STRING("", readout().note);
}

void test_the_patience_is_counted_from_the_phases_start() {
    shot.start(plan({phase(10, Controlled::Flow, 4.0f), phase(20, Controlled::Pressure, 9.0f)}));
    hold(0, 10000, reading(0.5f, 4.0f, Controlled::Flow, 4.0f));
    TEST_ASSERT_EQUAL_STRING("", readout().note); // a flow phase asks for no pressure
    shot.phaseChanged(1, 10000);
    hold(10250, 17750, reading(0.5f, 9.0f));
    TEST_ASSERT_EQUAL_STRING("", readout().note);
    shot.record(18000, reading(0.5f, 9.0f));
    TEST_ASSERT_EQUAL_STRING("No pressure", readout().note);
}

void test_a_low_target_is_not_a_shortfall() {
    shot.start(plan({phase(30, Controlled::Pressure, 1.5f)}));
    hold(0, 20000, reading(0.2f, 1.0f, Controlled::Pressure, 1.5f));
    TEST_ASSERT_EQUAL_STRING("", readout().note);
}

void test_a_shortfall_is_said_before_a_scale_change() {
    shot.start(plan({phase(30, Controlled::Pressure, 3.0f)}));
    hold(0, 9000, reading(0.2f, 3.0f, Controlled::Pressure, 3.0f));
    shot.record(9250, reading(0.2f, 6.0f, Controlled::Pressure, 3.0f)); // flow passes the top of 4
    TEST_ASSERT_TRUE(shot.scaleSaid());
    TEST_ASSERT_EQUAL_STRING("No pressure", readout().note);
}

void test_the_finished_centre_without_a_scale() {
    shot.start(nineBar(28.0f));
    Reading r = reading(9.2f, 4.0f);
    hold(0, 14000, r);
    r.pressure = 9.0f;
    r.temperature = 80.5f;
    hold(14250, 20000, r);
    r.temperature = 88.7f;
    hold(20250, 28000, r);
    shot.finish(28070, Exit::Finished);
    const Readout out = readout();
    TEST_ASSERT_EQUAL_STRING("Finished", out.note);
    TEST_ASSERT_TRUE(out.noteTone == Tone::Soft);
    TEST_ASSERT_EQUAL_STRING("28.1", out.hero);
    TEST_ASSERT_EQUAL_STRING("s", out.heroUnit);
    TEST_ASSERT_EQUAL_STRING("", out.sub);
    TEST_ASSERT_EQUAL(2, out.columns);
    TEST_ASSERT_EQUAL_STRING("9.2", out.column[0].value);
    TEST_ASSERT_EQUAL_STRING("peak bar", out.column[0].caption);
    TEST_ASSERT_EQUAL_STRING("4.0", out.column[1].value);
    TEST_ASSERT_EQUAL_STRING("avg ml/s", out.column[1].caption);
    TEST_ASSERT_EQUAL_STRING("80", out.temperature);
    TEST_ASSERT_EQUAL_STRING("\xC2\xB0"
                             "C lowest",
                             out.temperatureUnit);
    TEST_ASSERT_TRUE(out.temperatureTone == Tone::TempLow);
}

void test_the_finished_centre_with_a_scale() {
    shot.start(nineBar(40.0f, 36.0f, 18.0f));
    Reading r = reading(9.0f, 5.0f);
    r.scale = true;
    r.weight = 34.0f;
    hold(0, 27250, r);
    shot.finish(27300, Exit::TargetReached);
    shot.weigh(36.6f);
    const Readout out = readout();
    TEST_ASSERT_EQUAL_STRING("Target reached", out.note);
    TEST_ASSERT_EQUAL_STRING("36.6", out.hero);
    TEST_ASSERT_EQUAL_STRING("g", out.heroUnit);
    TEST_ASSERT_EQUAL_STRING("in 27.3 s \xE2\x80\xA2 1 : 2.0", out.sub);
    TEST_ASSERT_TRUE(out.subStrong);
    TEST_ASSERT_EQUAL(2, out.columns); // the time moved into the line above
    TEST_ASSERT_EQUAL_STRING("peak bar", out.column[0].caption);
}

void test_a_profile_without_a_dose_has_no_ratio() {
    shot.start(nineBar(40.0f, 36.0f, 0.0f));
    Reading r = reading(9.0f, 5.0f);
    r.scale = true;
    r.weight = 36.2f;
    hold(0, 27250, r);
    shot.finish(27300, Exit::TargetReached);
    TEST_ASSERT_EQUAL_STRING("in 27.3 s", readout().sub);
}

void test_the_finished_screen_says_how_the_shot_ended() {
    const struct {
        Exit exit;
        const char *word;
    } cases[] = {{Exit::Finished, "Finished"},
                 {Exit::TargetReached, "Target reached"},
                 {Exit::Stopped, "Stopped"},
                 {Exit::Safety, "Safety stop"}};
    for (const auto &c : cases) {
        shot.start(nineBar(28.0f));
        hold(0, 12000, reading(9.0f, 2.0f));
        shot.finish(12000, c.exit);
        TEST_ASSERT_EQUAL_STRING(c.word, readout().note);
        TEST_ASSERT_EQUAL_STRING(c.word, readout(View::Glance).note);
        TEST_ASSERT_TRUE(readout().noteTone == Tone::Soft);
    }
}

void test_a_shot_that_built_no_pressure_says_so() {
    shot.start(nineBar(28.0f));
    hold(0, 28000, reading(0.1f, 10.8f));
    shot.finish(28000, Exit::Finished);
    const Readout out = readout();
    TEST_ASSERT_EQUAL_STRING("No pressure built", out.note);
    TEST_ASSERT_TRUE(out.noteTone == Tone::Warn);
    TEST_ASSERT_EQUAL_STRING("0.1", out.column[0].value);
    TEST_ASSERT_EQUAL_STRING("10.8", out.column[1].value); // the average of the whole shot
}

void test_a_short_stop_is_not_a_shot_without_pressure() {
    shot.start(nineBar(28.0f));
    hold(0, 5000, reading(0.1f, 10.8f));
    shot.finish(5000, Exit::Stopped);
    TEST_ASSERT_EQUAL_STRING("Stopped", readout().note);
}

void test_the_temperature_colour_reaches_the_readout() {
    shot.start(nineBar(28.0f));
    Reading r = reading(9.0f, 2.0f);
    r.temperature = 0.0f;
    shot.record(0, r);
    TEST_ASSERT_EQUAL_STRING("", readout().temperature); // no reading yet
    r.temperature = 91.2f;
    shot.record(250, r);
    TEST_ASSERT_EQUAL_STRING("91", readout().temperature);
    TEST_ASSERT_TRUE(readout().temperatureTone == Tone::TempInRange);
    r.temperature = 90.9f;
    for (uint32_t ms = 300; ms <= 1200; ms += 50) // a pass every 50 ms: the second is four samples, not four passes
        shot.record(ms, r);
    TEST_ASSERT_TRUE(readout().temperatureTone == Tone::TempInRange);
    shot.record(1250, r);
    TEST_ASSERT_EQUAL_STRING("90", readout().temperature);
    TEST_ASSERT_TRUE(readout().temperatureTone == Tone::TempLow);
    r.temperature = 96.0f;
    hold(1750, 2750, r);
    TEST_ASSERT_TRUE(readout().temperatureTone == Tone::TempHigh);
}

// ---- the ring's geometry ----------------------------------------------------------------------------------------

void test_edge_table_is_the_sine() {
    for (int k = 0; k <= QUADRANT_SLOTS; k++) {
        const double want = std::sin(k * PI / 2 / QUADRANT_SLOTS) * 32768.0;
        TEST_ASSERT_TRUE(std::fabs(want - detail::EDGES.sin[k]) <= 0.51);
    }
}

void test_every_pixel_has_one_slot_and_it_is_the_angles() {
    int inGap = 0;
    for (int y = 0; y < SIZE; y++) {
        for (int x = 0; x < SIZE; x++) {
            const int dx2 = 2 * (x - CENTRE) + 1, dy2 = 2 * (y - CENTRE) + 1;
            const int slot = slotOf(dx2, dy2);
            double degrees = std::atan2(static_cast<double>(dx2), static_cast<double>(-dy2)) * 180.0 / PI; // from 12
            degrees = std::fmod(degrees - 210.0 + 720.0, 360.0);                                           // from 7
            if (slot < 0) {
                inGap++;
                TEST_ASSERT_TRUE(degrees > 300.0 - 0.01);
                continue;
            }
            TEST_ASSERT_TRUE(slot < RING_SLOTS);
            // Within a hundredth of a degree of the slot: the table is 15 bits.
            TEST_ASSERT_TRUE(degrees > slot * 0.75 - 0.01 && degrees < (slot + 1) * 0.75 + 0.01);
        }
    }
    // The gap is a sixth of the turn: of the square, a triangle 240 high and 240 tan 30 to each side.
    TEST_ASSERT_INT_WITHIN(300, static_cast<int>(240.0 * 240.0 * std::tan(PI / 6)), inGap);
}

void test_the_ring_runs_from_seven_to_five() {
    TEST_ASSERT_EQUAL(0, slotOf(-241, 415));  // just past 7 o'clock
    TEST_ASSERT_EQUAL(79, slotOf(-401, 3));   // just before 9
    TEST_ASSERT_EQUAL(80, slotOf(-401, -3));  // just after
    TEST_ASSERT_EQUAL(199, slotOf(-3, -401)); // just before 12
    TEST_ASSERT_EQUAL(200, slotOf(3, -401));  // just after
    TEST_ASSERT_EQUAL(320, slotOf(401, 3));   // just after 3
    TEST_ASSERT_EQUAL(399, slotOf(241, 415)); // just before 5
    TEST_ASSERT_EQUAL(-1, slotOf(1, 401));    // 6 o'clock: the gap
    TEST_ASSERT_EQUAL(-1, slotOf(-199, 401));
    TEST_ASSERT_EQUAL(-1, slotOf(199, 401));
}

void test_the_hand_is_at_twelve_halfway_through() {
    shot.start(nineBar(28.0f));
    hold(0, 14000, reading(9.0f, 2.0f));
    describe(shot, View::Dial, face);
    int hands = 0;
    for (int k = 0; k < RING_SLOTS; k++)
        hands += (face.slots[k].flags & SLOT_HAND) != 0;
    TEST_ASSERT_EQUAL(2, hands);
    TEST_ASSERT_TRUE(face.slots[200].flags & SLOT_HAND);
    TEST_ASSERT_TRUE(face.slots[201].flags & SLOT_HAND);
    paintAll(picture.data(), face, C);
    // Straight up from the centre, across both bands and the time band.
    for (const int radius : {FLOW_BASE + 1, 140, 166, 190, 222, 230, 237})
        TEST_ASSERT_EQUAL_UINT16(C.text, picture[(CENTRE - 1 - radius) * SIZE + CENTRE]);
    TEST_ASSERT_EQUAL_UINT16(C.background, picture[(CENTRE - 1 - (FLOW_BASE - 3)) * SIZE + CENTRE]); // it stops at the flow band
}

void test_a_finished_shot_has_no_hand() {
    shot.start(nineBar(28.0f));
    hold(0, 14000, reading(9.0f, 2.0f));
    shot.finish(14000, Exit::Stopped);
    describe(shot, View::Dial, face);
    for (int k = 0; k < RING_SLOTS; k++)
        TEST_ASSERT_FALSE(face.slots[k].flags & SLOT_HAND);
}

// ---- the time band ----------------------------------------------------------------------------------------------

void test_time_band_is_done_planned_and_beyond() {
    shot.start(plan({phase(20, Controlled::Pressure, 9.0f)}));
    hold(0, 8000, reading(9.0f, 2.0f));
    paintFace(View::Dial);
    TEST_ASSERT_EQUAL_UINT16(C.track[TRACK_DONE], at(picture, 4000, 20000, 232));
    TEST_ASSERT_EQUAL_UINT16(C.track[TRACK_PLANNED], at(picture, 15000, 20000, 232));
    // A plan shorter than its ring: 7 s on the least ring, 10 s.
    shot.start(plan({phase(7, Controlled::Pressure, 9.0f)}));
    hold(0, 3000, reading(9.0f, 2.0f));
    paintFace(View::Dial);
    TEST_ASSERT_EQUAL_UINT16(C.track[TRACK_DONE], at(picture, 1500, 10000, 232));
    TEST_ASSERT_EQUAL_UINT16(C.track[TRACK_PLANNED], at(picture, 5000, 10000, 232));
    TEST_ASSERT_EQUAL_UINT16(C.track[TRACK_BEYOND], at(picture, 9000, 10000, 232));
    // The band's own edges: 226 to 238.5, and the panel's edge at 240.
    assertRay({C.background, C.track[TRACK_DONE], C.background, C.black}, ray(60, 224.0, 241.5));
}

void test_time_band_has_a_gap_every_ten_seconds() {
    shot.start(nineBar(28.0f));
    hold(0, 14000, reading(9.0f, 2.0f));
    describe(shot, View::Dial, face);
    std::vector<int> gaps;
    for (int k = 0; k < RING_SLOTS; k++)
        if (face.slots[k].track == TRACK_GAP)
            gaps.push_back(k);
    // 10 s and 20 s of 28 s are at slots 142.9 and 285.7: three slots each. None at 0 or at the end.
    const int want[] = {141, 142, 143, 284, 285, 286};
    TEST_ASSERT_EQUAL(6, static_cast<int>(gaps.size()));
    TEST_ASSERT_EQUAL_INT_ARRAY(want, gaps.data(), 6);
    // A ring that ends on a boundary has no gap at its end.
    shot.start(nineBar(30.0f));
    describe(shot, View::Dial, face);
    TEST_ASSERT_FALSE(face.slots[RING_SLOTS - 1].track == TRACK_GAP);
    TEST_ASSERT_TRUE(face.slots[133].track == TRACK_GAP);
    TEST_ASSERT_TRUE(face.slots[266].track == TRACK_GAP);
    // Narrow segments have a gap of one slot: 400 s is ten slots to a segment.
    shot.start(nineBar(400.0f));
    describe(shot, View::Dial, face);
    int narrow = 0;
    for (int k = 0; k < RING_SLOTS; k++)
        narrow += face.slots[k].track == TRACK_GAP;
    TEST_ASSERT_EQUAL(39, narrow);
}

void test_every_second_phase_is_a_shade_darker() {
    shot.start(
        plan({phase(10, Controlled::Flow, 4.0f), phase(10, Controlled::Pressure, 9.0f), phase(10, Controlled::Pressure, 6.0f)}));
    hold(0, 10000, reading(1.0f, 4.0f, Controlled::Flow, 4.0f));
    shot.phaseChanged(1, 10000);
    hold(10250, 15000, reading(9.0f, 2.0f));
    paintFace(View::Dial);
    TEST_ASSERT_EQUAL_UINT16(C.track[TRACK_DONE], at(picture, 5000, 30000, 232));
    TEST_ASSERT_EQUAL_UINT16(C.track[TRACK_DONE_ODD], at(picture, 12500, 30000, 232));
    TEST_ASSERT_EQUAL_UINT16(C.track[TRACK_PLANNED_ODD], at(picture, 17500, 30000, 232));
    TEST_ASSERT_EQUAL_UINT16(C.track[TRACK_PLANNED], at(picture, 25000, 30000, 232));
}

void test_time_still_allowed_is_dimmer_when_weight_ends_the_shot() {
    shot.start(nineBar(40.0f, 36.0f, 18.0f));
    Reading r = reading(9.0f, 2.0f);
    r.scale = true;
    r.weight = 10.0f;
    hold(0, 10000, r);
    paintFace(View::Dial);
    TEST_ASSERT_EQUAL_UINT16(C.track[TRACK_DONE], at(picture, 5000, 40000, 232));
    TEST_ASSERT_EQUAL_UINT16(C.track[TRACK_CAPPED], at(picture, 25000, 40000, 232));
}

void test_a_finished_shots_time_band_has_no_plan() {
    shot.start(nineBar(40.0f));
    hold(0, 27000, reading(9.0f, 2.0f));
    shot.finish(27000, Exit::TargetReached);
    paintFace(View::Dial);
    TEST_ASSERT_EQUAL_UINT16(C.track[TRACK_DONE], at(picture, 26000, 40000, 232));
    TEST_ASSERT_EQUAL_UINT16(C.track[TRACK_BEYOND], at(picture, 28000, 40000, 232));
    TEST_ASSERT_EQUAL_UINT16(C.track[TRACK_BEYOND], at(picture, 39000, 40000, 232));
    // And nothing is drawn in the bands past the end.
    for (int k = 0; k < RING_SLOTS; k++)
        if (slotMs(k, 40000) > 27000)
            TEST_ASSERT_EQUAL_UINT8(0, face.slots[k].flags);
}

// ---- the two bands ----------------------------------------------------------------------------------------------

void test_half_scale_fills_half_the_band() {
    shot.start(nineBar(28.0f)); // top 12
    hold(0, 14000, reading(6.0f, 3.0f));
    paintFace(View::Dial);
    // Slot 100 is behind the hand and in the off part of a dash. Pressure: the zero line to 170, the fill to 191, its
    // bright edge to 194 (6 of 12 is half of 48 px), the half-scale line just above it, full scale at 221 to 223.
    assertRay({C.faint, C.pressureFill, C.pressure, C.hairline, C.background, C.hairline, C.background}, ray(100, 168.8, 225.2));
    // Flow at a quarter of the scale: 114 + 12, with the half-scale line clear above it at 138, and full scale at 165 to 167.
    assertRay({C.faint, C.flowFill, C.flow, C.background, C.hairline, C.background, C.hairline}, ray(100, 112.8, 166.2));
    TEST_ASSERT_EQUAL_UINT16(C.pressureFill, at(picture, slotMs(100, 28000), 28000, 189.5));
    TEST_ASSERT_EQUAL_UINT16(C.pressure, at(picture, slotMs(100, 28000), 28000, 192.5));
    TEST_ASSERT_EQUAL_UINT16(C.background, at(picture, slotMs(100, 28000), 28000, 196.5));
    TEST_ASSERT_EQUAL_UINT16(C.flow, at(picture, slotMs(100, 28000), 28000, 124.5));
    TEST_ASSERT_EQUAL_UINT16(C.background, at(picture, slotMs(100, 28000), 28000, 128));
}

void test_the_bands_ahead_of_the_hand_are_empty_but_for_their_lines() {
    shot.start(plan({phase(28)})); // no target: nothing planned
    hold(0, 14000, reading(6.0f, 3.0f, Controlled::None, 0.0f));
    paintFace(View::Dial);
    assertRay({C.faint, C.background, C.hairline, C.background, C.hairline, C.background}, ray(300, 168.8, 225.2));
    assertRay({C.faint, C.background, C.hairline, C.background, C.hairline}, ray(300, 112.8, 166.2));
}

void test_the_first_slot_is_the_value_axis() {
    shot.start(nineBar(28.0f));
    hold(0, 14000, reading(6.0f, 3.0f));
    paintFace(View::Dial);
    assertRay({C.faint, C.hairline, C.background}, ray(0, 168.8, 225.2));
    assertRay({C.faint, C.hairline}, ray(0, 112.8, 166.2));
}

void test_a_reading_of_zero_keeps_its_edge() {
    shot.start(nineBar(28.0f));
    hold(0, 20000, reading(0.0f, 10.8f));
    paintFace(View::Dial);
    for (const int k : {28, 142, 250}) // three pixels of edge on the zero line, and nothing above them
        assertRay({C.faint, C.pressure, C.background}, ray(k, 168.8, 190.0));
}

void test_a_reading_over_the_top_is_drawn_just_past_full_scale() {
    shot.start(nineBar(28.0f));
    hold(0, 14000, reading(9.0f, 30.0f)); // past 16
    paintFace(View::Dial);
    TEST_ASSERT_EQUAL(16, shot.top());
    // Full scale is 162; the edge ends a pixel past it, under the full-scale line at 165.
    assertRay({C.faint, C.flowFill, C.flow, C.background, C.hairline}, ray(100, 112.8, 166.2));
    TEST_ASSERT_EQUAL_UINT16(C.flow, at(picture, slotMs(100, 28000), 28000, 161.5));
}

void test_a_steep_rise_is_a_joined_edge() {
    shot.start(nineBar(100.0f)); // one sample to a slot: the steepest a trace can be
    hold(0, 10000, reading(1.0f, 2.0f));
    hold(10250, 20000, reading(9.0f, 2.0f));
    describe(shot, View::Dial, face);
    int steps = 0;
    for (int k = 1; k < RING_SLOTS; k++) {
        if (!(face.slots[k].flags & SLOT_BEHIND) || !(face.slots[k - 1].flags & SLOT_BEHIND))
            continue;
        // No gap in radius between one slot's edge and the next's.
        const BandSlot &a = face.slots[k - 1].pressure, &b = face.slots[k].pressure;
        TEST_ASSERT_TRUE(a.edge <= b.reading && b.edge <= a.reading);
        steps += b.reading > a.reading + 40; // more than 10 px in one slot
    }
    TEST_ASSERT_TRUE(steps >= 1);
}

void test_a_slot_between_two_samples_is_on_the_line_between_them() {
    shot.start(nineBar(10.0f)); // 25 ms a slot: ten slots to a sample
    shot.record(0, reading(0.0f, 0.0f));
    shot.record(250, reading(6.0f, 0.0f));
    shot.record(500, reading(6.0f, 0.0f));
    describe(shot, View::Dial, face);
    // Samples sit at the middle of their quarter second, 125 ms and 375 ms. Halfway is 250 ms, between slots 9 and 10.
    const uint16_t at3 = detail::radiusQ(PRESSURE_BASE, PRESSURE_TOP, 3.0f, 12);
    TEST_ASSERT_UINT16_WITHIN(3, at3,
                              static_cast<uint16_t>((face.slots[9].pressure.reading + face.slots[10].pressure.reading) / 2));
    for (int k = 6; k < 15; k++)
        TEST_ASSERT_TRUE(face.slots[k].pressure.reading < face.slots[k + 1].pressure.reading);
    TEST_ASSERT_EQUAL_UINT16(detail::radiusQ(PRESSURE_BASE, PRESSURE_TOP, 6.0f, 12), face.slots[17].pressure.reading);
}

void test_the_glance_view_has_no_bands() {
    shot.start(nineBar(28.0f));
    hold(0, 14000, reading(6.0f, 3.0f));
    paintFace(View::Glance);
    TEST_ASSERT_EQUAL(0, count(picture, C.pressure) + count(picture, C.pressureFill) + count(picture, C.pressurePlan));
    TEST_ASSERT_EQUAL(0, count(picture, C.flow) + count(picture, C.flowFill));
    TEST_ASSERT_EQUAL(0, count(picture, C.faint) + count(picture, C.hairline) + count(picture, C.separator));
    // Its time band is wider: 213 to 238.5.
    assertRay({C.background, C.track[TRACK_DONE], C.background, C.black}, ray(100, 206.0, 241.5));
    assertRay({C.background, C.track[TRACK_PLANNED], C.background, C.black}, ray(300, 206.0, 241.5));
    TEST_ASSERT_EQUAL_UINT16(C.track[TRACK_DONE], at(picture, slotMs(100, 28000), 28000, 214.5));
    TEST_ASSERT_EQUAL_UINT16(C.background, at(picture, slotMs(100, 28000), 28000, 211.5));
    // And the hand crosses only that band.
    TEST_ASSERT_EQUAL_UINT16(C.text, picture[(CENTRE - 1 - 225) * SIZE + CENTRE]);
    TEST_ASSERT_EQUAL_UINT16(C.background, picture[(CENTRE - 1 - 208) * SIZE + CENTRE]);
    for (int k = 0; k < RING_SLOTS; k++) // nothing of the bands is described, so nothing of them is repainted
        TEST_ASSERT_EQUAL_UINT8(0, face.slots[k].flags & ~SLOT_HAND);
}

// ---- targets ----------------------------------------------------------------------------------------------------

// The colours on the circle of `radius`, one per slot from..to-1.
std::vector<uint16_t> along(int from, int to, double radius) {
    std::vector<uint16_t> colours;
    for (int k = from; k < to; k++)
        colours.push_back(at(picture, slotMs(k, 1000.0), 1000.0, radius));
    return colours;
}

void test_a_missed_target_is_dashes_at_its_value() {
    shot.start(nineBar(28.0f)); // top 12: 9 bar is at 170 + 36 = 206
    hold(0, 20000, reading(0.0f, 10.8f));
    paintFace(View::Dial);
    const std::vector<uint16_t> row = along(60, 72, 206);
    for (int i = 0; i < 12; i++) // three slots on, three off, starting on a multiple of six
        TEST_ASSERT_EQUAL_UINT16(i % 6 < 3 ? C.pressurePlan : C.background, row[i]);
    // Two and a half pixels thick, above the edge at zero.
    assertRay(
        {C.faint, C.pressure, C.background, C.hairline, C.background, C.pressurePlan, C.background, C.hairline, C.background},
        ray(61, 168.8, 225.2));
    TEST_ASSERT_EQUAL_UINT16(C.background, at(picture, slotMs(61, 28000), 28000, 203.5));
    TEST_ASSERT_EQUAL_UINT16(C.background, at(picture, slotMs(61, 28000), 28000, 208.5));
    TEST_ASSERT_EQUAL(0, count(picture, C.flowPlan)); // the phase controls pressure: no flow target
}

void test_no_dashes_where_the_shot_is_on_target() {
    shot.start(nineBar(28.0f));
    hold(0, 20000, reading(9.0f, 2.0f));
    paintFace(View::Dial);
    for (const uint16_t colour : along(20, 280, 204.5)) // the trace's edge, unbroken
        TEST_ASSERT_EQUAL_UINT16(C.pressure, colour);
    shot.finish(20000, Exit::Stopped); // so that no plan is ahead
    paintFace(View::Dial);
    TEST_ASSERT_EQUAL(0, count(picture, C.pressurePlan));
    // A reading within 3 px of the target hides it too: 8.5 bar is 2 px under.
    shot.start(nineBar(28.0f));
    hold(0, 20000, reading(8.5f, 2.0f));
    shot.finish(20000, Exit::Stopped);
    paintFace(View::Dial);
    TEST_ASSERT_EQUAL(0, count(picture, C.pressurePlan));
    // 8 bar is 4 px under: drawn.
    shot.start(nineBar(28.0f));
    hold(0, 20000, reading(8.0f, 2.0f));
    shot.finish(20000, Exit::Stopped);
    paintFace(View::Dial);
    TEST_ASSERT_TRUE(count(picture, C.pressurePlan) > 0);
}

void test_an_overshot_target_is_drawn_over_the_fill() {
    shot.start(plan({phase(28, Controlled::Pressure, 6.0f)})); // top 8: 6 bar is at 206, 8 bar at 218
    hold(0, 20000, reading(8.0f, 2.0f, Controlled::Pressure, 6.0f));
    paintFace(View::Dial);
    const std::vector<uint16_t> row = along(60, 72, 206);
    for (int i = 0; i < 12; i++)
        TEST_ASSERT_EQUAL_UINT16(i % 6 < 3 ? C.pressurePlan : C.pressureFill, row[i]);
}

void test_the_target_behind_the_hand_is_the_one_applied() {
    shot.start(plan({phase(20, Controlled::Pressure, 9.0f)}));
    for (uint32_t ms = 0; ms <= 10000; ms += 250) // the controller eases from 0 to 9 bar over 10 s; the puck gives nothing
        shot.record(ms, reading(0.0f, 5.0f, Controlled::Pressure, 9.0f * ms / 10000.0f));
    describe(shot, View::Dial, face);
    uint16_t before = 0;
    for (int k = 20; k < 195; k++) { // the dashes climb with the target
        TEST_ASSERT_TRUE(face.slots[k].pressure.target >= before);
        before = face.slots[k].pressure.target;
    }
    TEST_ASSERT_EQUAL_UINT16(detail::radiusQ(PRESSURE_BASE, PRESSURE_TOP, 4.5f, 12), face.slots[100].pressure.target);
    // Ahead of the hand it is the phase's target, flat.
    for (int k = 205; k < RING_SLOTS; k++)
        TEST_ASSERT_EQUAL_UINT16(detail::radiusQ(PRESSURE_BASE, PRESSURE_TOP, 9.0f, 12), face.slots[k].pressure.target);
}

void test_the_plan_ahead_is_dashes_in_the_band_each_phase_controls() {
    shot.start(plan({phase(10, Controlled::Flow, 4.0f), phase(20, Controlled::Pressure, 9.0f)})); // top 12
    hold(0, 4000, reading(1.0f, 4.0f, Controlled::Flow, 4.0f));
    paintFace(View::Dial);
    const uint16_t flowTarget = detail::radiusQ(FLOW_BASE, FLOW_TOP, 4.0f, 12);
    const uint16_t pressureTarget = detail::radiusQ(PRESSURE_BASE, PRESSURE_TOP, 9.0f, 12);
    for (int k = 60; k < 133; k++) { // the rest of the flow phase
        TEST_ASSERT_EQUAL_UINT16(flowTarget, face.slots[k].flow.target);
        TEST_ASSERT_EQUAL_UINT16(0, face.slots[k].pressure.target);
    }
    for (int k = 134; k < RING_SLOTS; k++) { // the pressure phase
        TEST_ASSERT_EQUAL_UINT16(0, face.slots[k].flow.target);
        TEST_ASSERT_EQUAL_UINT16(pressureTarget, face.slots[k].pressure.target);
    }
    TEST_ASSERT_EQUAL_UINT16(C.flowPlan, at(picture, slotMs(90, 30000), 30000, 130));
    TEST_ASSERT_EQUAL_UINT16(C.pressurePlan, at(picture, slotMs(300, 30000), 30000, 206));
    TEST_ASSERT_EQUAL_UINT16(C.background, at(picture, slotMs(303, 30000), 30000, 206));
}

void test_a_phase_that_ends_early_moves_the_next_ones_dashes_and_line() {
    shot.start(plan({phase(10, Controlled::Flow, 4.0f), phase(20, Controlled::Pressure, 9.0f)}));
    hold(0, 7000, reading(1.0f, 4.0f, Controlled::Flow, 4.0f));
    describe(shot, View::Dial, face);
    TEST_ASSERT_TRUE(face.slots[133].flags & SLOT_PHASE_START); // planned at 10 s of 30
    shot.phaseChanged(1, 7000);
    shot.record(7250, reading(1.0f, 4.0f, Controlled::Pressure, 9.0f));
    paintFace(View::Dial);
    TEST_ASSERT_FALSE(face.slots[133].flags & SLOT_PHASE_START);
    TEST_ASSERT_TRUE(face.slots[93].flags & SLOT_PHASE_START); // 7 s of 30
    const uint16_t pressureTarget = detail::radiusQ(PRESSURE_BASE, PRESSURE_TOP, 9.0f, 12);
    for (int k = 100; k < 350; k++)
        TEST_ASSERT_EQUAL_UINT16(pressureTarget, face.slots[k].pressure.target);
    // The line crosses both bands: inside the trace it is the fill's darker shade, above it the separator.
    const double ms = slotMs(93, 30000);
    TEST_ASSERT_EQUAL_UINT16(C.flowInside, at(picture, ms, 30000, 118));
    TEST_ASSERT_EQUAL_UINT16(C.separator, at(picture, ms, 30000, 150));
    TEST_ASSERT_EQUAL_UINT16(C.separator, at(picture, ms, 30000, 200));
}

void test_a_planned_phase_start_goes_when_the_shot_ends_before_it() {
    shot.start(plan({phase(10, Controlled::Flow, 4.0f), phase(20, Controlled::Pressure, 9.0f)}));
    hold(0, 5000, reading(1.0f, 4.0f, Controlled::Flow, 4.0f));
    shot.finish(5000, Exit::Stopped);
    describe(shot, View::Dial, face);
    for (int k = 0; k < RING_SLOTS; k++)
        TEST_ASSERT_FALSE(face.slots[k].flags & SLOT_PHASE_START);
}

// ---- the rescale ------------------------------------------------------------------------------------------------

void test_after_a_rescale_the_trace_is_drawn_to_the_new_top() {
    shot.start(plan({phase(45, Controlled::Flow, 2.5f)})); // top 4
    hold(0, 30000, reading(2.0f, 2.5f, Controlled::Flow, 2.5f));
    describe(shot, View::Dial, face);
    TEST_ASSERT_EQUAL_UINT16(4 * (PRESSURE_BASE + 24), face.slots[100].pressure.reading); // 2 of 4: half the band
    shot.record(30250, reading(6.8f, 2.5f, Controlled::Flow, 2.5f));
    hold(30500, 33000, reading(6.8f, 2.5f, Controlled::Flow, 2.5f));
    describe(shot, View::Dial, face);
    TEST_ASSERT_EQUAL_UINT16(4 * (PRESSURE_BASE + 12), face.slots[100].pressure.reading);                 // 2 of 8: a quarter
    TEST_ASSERT_EQUAL_UINT16(detail::radiusQ(FLOW_BASE, FLOW_TOP, 2.5f, 8), face.slots[350].flow.target); // the plan too
}

void test_the_rings_last_slot_is_on_the_new_scale_too() {
    shot.start(nineBar(28.0f)); // top 12
    hold(0, 10000, reading(9.0f, 2.0f));
    hold(10250, 28750, reading(13.0f, 2.0f)); // top 16, long ago; the ring grows only past 29 s
    TEST_ASSERT_EQUAL_UINT32(28000, shot.spanMs());
    describe(shot, View::Dial, face);
    const uint16_t want = detail::radiusQ(PRESSURE_BASE, PRESSURE_TOP, 13.0f, 16);
    for (int k = 390; k < RING_SLOTS; k++)
        TEST_ASSERT_EQUAL_UINT16(want, face.slots[k].pressure.reading);
}

void test_the_wipe_redraws_from_the_rings_start_to_the_hand() {
    shot.start(plan({phase(45, Controlled::Flow, 2.5f)}));
    hold(0, 30000, reading(2.0f, 2.5f, Controlled::Flow, 2.5f));
    shot.record(30250, reading(6.8f, 2.5f, Controlled::Flow, 2.5f));
    shot.record(30625, reading(6.8f, 2.5f, Controlled::Flow, 2.5f)); // halfway through the wipe
    describe(shot, View::Dial, face);
    const int hand = static_cast<int>(30625.0 / 45000.0 * RING_SLOTS);
    TEST_ASSERT_EQUAL_UINT16(4 * (PRESSURE_BASE + 12), face.slots[hand / 4].pressure.reading);     // redrawn: 2 of 8
    TEST_ASSERT_EQUAL_UINT16(4 * (PRESSURE_BASE + 24), face.slots[hand * 3 / 4].pressure.reading); // not yet: 2 of 4
}

// ---- the centre, the stop control and the dots ------------------------------------------------------------------

void test_the_centre_fills_to_the_weight() {
    shot.start(nineBar(40.0f, 36.0f, 18.0f));
    Reading r = reading(9.0f, 2.0f);
    r.scale = true;
    r.weight = 18.0f;
    hold(0, 15000, r);
    paintFace(View::Dial);
    TEST_ASSERT_TRUE(face.cup);
    TEST_ASSERT_EQUAL(240, face.fillRow); // half: the lower half of the disc
    TEST_ASSERT_EQUAL_UINT16(C.cupTop, picture[240 * SIZE + 240]);
    TEST_ASSERT_EQUAL_UINT16(C.cupTop, picture[241 * SIZE + 240]);
    TEST_ASSERT_EQUAL_UINT16(C.coffee, picture[242 * SIZE + 240]);
    TEST_ASSERT_EQUAL_UINT16(C.coffee, picture[345 * SIZE + 240]);
    TEST_ASSERT_EQUAL_UINT16(C.background, picture[239 * SIZE + 240]);
    TEST_ASSERT_EQUAL_UINT16(C.cupEdge, picture[200 * SIZE + (240 - 103)]); // the cup's rim above the level
    TEST_ASSERT_EQUAL_UINT16(C.coffee, picture[300 * SIZE + (240 - 92)]);   // and no rim under it
    TEST_ASSERT_EQUAL_UINT16(C.background, picture[200 * SIZE + 240]);
    r.weight = 36.0f;
    shot.record(25000, r);
    paintFace(View::Dial);
    TEST_ASSERT_EQUAL(129, face.fillRow); // full: the disc's first row
    TEST_ASSERT_EQUAL_UINT16(C.cupTop, picture[129 * SIZE + 240]);
    TEST_ASSERT_EQUAL(0, count(picture, C.cupEdge));
    // The glance view's cup is the whole face.
    paintFace(View::Glance);
    TEST_ASSERT_EQUAL(35, face.fillRow);
    TEST_ASSERT_EQUAL_UINT16(C.coffee, picture[100 * SIZE + 240]);
    TEST_ASSERT_EQUAL_UINT16(C.coffee, picture[240 * SIZE + 60]);
}

void test_the_centre_is_empty_without_a_scale_or_a_weight_target() {
    shot.start(nineBar(40.0f, 36.0f, 18.0f)); // a weight target, no scale
    hold(0, 15000, reading(9.0f, 2.0f));
    paintFace(View::Dial);
    TEST_ASSERT_FALSE(face.cup);
    TEST_ASSERT_EQUAL(SIZE, face.fillRow);
    TEST_ASSERT_EQUAL(0, count(picture, C.coffee) + count(picture, C.cupEdge) + count(picture, C.cupTop));
    shot.start(nineBar(28.0f)); // a scale, no weight target
    Reading r = reading(9.0f, 2.0f);
    r.scale = true;
    r.weight = 20.0f;
    hold(0, 15000, r);
    paintFace(View::Dial);
    TEST_ASSERT_FALSE(face.cup);
    TEST_ASSERT_EQUAL(0, count(picture, C.coffee) + count(picture, C.cupEdge) + count(picture, C.cupTop));
}

void test_an_empty_cup_has_its_rim() {
    shot.start(nineBar(40.0f, 36.0f, 18.0f));
    Reading r = reading(9.0f, 2.0f);
    r.scale = true;
    r.weight = 0.0f;
    hold(0, 2000, r);
    paintFace(View::Dial);
    TEST_ASSERT_TRUE(face.cup);
    TEST_ASSERT_EQUAL(0, count(picture, C.coffee));
    TEST_ASSERT_EQUAL_UINT16(C.cupEdge, picture[240 * SIZE + (240 - 110)]);
    TEST_ASSERT_EQUAL_UINT16(C.background, picture[240 * SIZE + (240 - 108)]);
}

void test_the_stop_control_has_a_square_while_the_shot_runs() {
    shot.start(nineBar(28.0f));
    hold(0, 5000, reading(9.0f, 2.0f));
    for (const View view : {View::Dial, View::Glance}) {
        paintFace(view);
        int square = 0; // 22 px a side
        for (int y = 395; y <= 428; y++)
            for (int x = 223; x <= 256; x++)
                square += picture[y * SIZE + x] == C.text;
        TEST_ASSERT_EQUAL(22 * 22, square);
        TEST_ASSERT_EQUAL_UINT16(C.text, picture[401 * SIZE + 229]);
        TEST_ASSERT_EQUAL_UINT16(C.text, picture[422 * SIZE + 250]);
        TEST_ASSERT_EQUAL_UINT16(C.stopFill, picture[400 * SIZE + 239]);
        TEST_ASSERT_EQUAL_UINT16(C.stopFill, picture[411 * SIZE + 251]);
        TEST_ASSERT_EQUAL_UINT16(C.stopBorder, picture[411 * SIZE + 210]); // 29.5 px left of its centre
        TEST_ASSERT_EQUAL_UINT16(C.stopBorder, picture[441 * SIZE + 239]);
    }
    shot.finish(5000, Exit::Stopped);
    paintFace(View::Dial);
    TEST_ASSERT_EQUAL_UINT16(C.stopFill, picture[411 * SIZE + 239]); // the check is the view's image, not the picture's
    TEST_ASSERT_EQUAL_UINT16(C.stopBorder, picture[411 * SIZE + 210]);
}

void test_the_stop_control_lies_over_the_glance_views_cup() {
    shot.start(nineBar(40.0f, 36.0f, 18.0f));
    Reading r = reading(9.0f, 2.0f);
    r.scale = true;
    r.weight = 30.0f;
    hold(0, 20000, r);
    paintFace(View::Glance);
    TEST_ASSERT_EQUAL_UINT16(C.coffee, picture[411 * SIZE + 200]);
    TEST_ASSERT_EQUAL_UINT16(C.stopBorder, picture[411 * SIZE + 210]);
    TEST_ASSERT_EQUAL_UINT16(C.text, picture[411 * SIZE + 239]);
}

void test_two_dots_say_which_view_is_shown() {
    shot.start(nineBar(28.0f));
    hold(0, 5000, reading(9.0f, 2.0f));
    paintFace(View::Dial);
    TEST_ASSERT_EQUAL_UINT16(C.text, picture[462 * SIZE + 232]);
    TEST_ASSERT_EQUAL_UINT16(C.dotOff, picture[462 * SIZE + 246]);
    TEST_ASSERT_EQUAL_UINT16(C.background, picture[462 * SIZE + 239]);
    paintFace(View::Glance);
    TEST_ASSERT_EQUAL_UINT16(C.dotOff, picture[462 * SIZE + 232]);
    TEST_ASSERT_EQUAL_UINT16(C.text, picture[462 * SIZE + 246]);
}

void test_outside_the_panel_is_black_and_the_gap_is_background() {
    shot.start(nineBar(28.0f));
    hold(0, 27000, reading(9.0f, 2.0f));
    paintFace(View::Dial);
    TEST_ASSERT_EQUAL_UINT16(C.black, picture[0]);
    TEST_ASSERT_EQUAL_UINT16(C.black, picture[30 * SIZE + 450]);
    TEST_ASSERT_EQUAL_UINT16(C.black, picture[479 * SIZE + 479]);
    TEST_ASSERT_EQUAL_UINT16(C.background, picture[470 * SIZE + 239]); // 6 o'clock, at the time band's radius
    TEST_ASSERT_EQUAL_UINT16(C.background, picture[380 * SIZE + 180]); // in the gap, at the flow band's radius
    TEST_ASSERT_EQUAL_UINT16(C.background, picture[240 * SIZE + 240]); // the centre
}

void test_palette_is_mixed_from_the_theme() {
    const Theme dark{0x131313, 0xFAFAFA, 0x2CA4F6, 0x1FFBA3, 0x4A2E16, 0xE6B476};
    std::vector<uint32_t> asked;
    const Palette p = makePalette(dark, [&asked](uint32_t rgb) {
        asked.push_back(rgb);
        return static_cast<uint16_t>(asked.size());
    });
    TEST_ASSERT_EQUAL_HEX32(0x131313, asked[p.background - 1]);
    TEST_ASSERT_EQUAL_HEX32(0x000000, asked[p.black - 1]);
    TEST_ASSERT_EQUAL_HEX32(0xFAFAFA, asked[p.track[TRACK_DONE] - 1]);
    TEST_ASSERT_EQUAL_HEX32(0x2CA4F6, asked[p.pressure - 1]);
    TEST_ASSERT_EQUAL_HEX32(0x205C85, asked[p.pressureFill - 1]); // half and half, as the mock-up computes it
    TEST_ASSERT_EQUAL_HEX32(mixRgb(0xFAFAFA, 0x131313, 50), asked[p.track[TRACK_PLANNED] - 1]);
    TEST_ASSERT_EQUAL_HEX32(0x4A2E16, asked[p.coffee - 1]);
    TEST_ASSERT_EQUAL(p.background, p.track[TRACK_GAP]);
    TEST_ASSERT_EQUAL(p.faint, p.track[TRACK_BEYOND]);
}

// ---- painting what changed --------------------------------------------------------------------------------------

struct Painted {
    int boxes = 0;
    long area = 0;
};

// One render pass as the view makes it: describe, then paint what differs from what the buffer shows.
Painted pass(View view, Face &shown) {
    Painted painted;
    describe(shot, view, face);
    repaint(picture.data(), shown, face, C, [&painted](const Box &box) {
        painted.boxes++;
        painted.area += static_cast<long>(box.width()) * box.height();
    });
    return painted;
}

// A buffer nothing has been painted into: the other view is "shown", so the first pass paints everything.
Face &unpainted(View about) {
    Face &shown = *shownStore;
    shown = Face{};
    shown.view = about == View::Dial ? View::Glance : View::Dial;
    return shown;
}

void assertPictureIsAFullRepaint(const char *when) {
    paintAll(reference.data(), face, C);
    if (std::memcmp(picture.data(), reference.data(), picture.size() * sizeof(uint16_t)) == 0)
        return;
    for (int i = 0; i < SIZE * SIZE; i++) {
        if (picture[i] != reference[i]) {
            char message[120];
            snprintf(message, sizeof(message), "%s: pixel (%d, %d) is %u, a full repaint gives %u", when, i % SIZE, i / SIZE,
                     picture[i], reference[i]);
            TEST_FAIL_MESSAGE(message);
        }
    }
}

// A shot with everything in it: a flow phase that ends early, an eased target, a rescale, a scale, a phase that
// overruns and a ring that grows, painted pass by pass at the firmware's 100 ms. After every pass the picture must
// equal a full repaint.
void scriptedShot(View view, bool switchViews) {
    Face &shown = unpainted(view);
    shot.start(
        plan({phase(8, Controlled::Flow, 3.0f), phase(10, Controlled::Pressure, 6.0f), phase(6, Controlled::Pressure, 3.0f)},
             36.0f, 18.0f));
    ScriptedPuck puck;
    Reading r;
    r.scale = true;
    r.temperatureTarget = 93.0f;
    size_t phaseIndex = 0;
    char when[40];
    for (uint32_t ms = 0; ms <= 27000; ms += 100) {
        if (phaseIndex == 0 && ms >= 6000)
            shot.phaseChanged(phaseIndex = 1, 6000); // two seconds early
        if (phaseIndex == 1 && ms >= 19000)
            shot.phaseChanged(phaseIndex = 2, 19000); // three seconds late: it waited for a weight
        const Controlled controlled = phaseIndex == 0 ? Controlled::Flow : Controlled::Pressure;
        float target = 3.0f;
        if (phaseIndex == 1)
            target = ms < 8000 ? 6.0f * static_cast<float>(ms - 6000) / 2000.0f : 6.0f;
        puck.step(controlled, target, ms, r);
        if (ms >= 12000 && ms < 12400)
            r.pressure = 13.0f; // a spike past the top of 8
        r.weight = ms < 5000 ? 0.0f : static_cast<float>(ms - 5000) * 0.0017f;
        r.temperature = 94.0f - static_cast<float>(ms) * 0.0004f;
        shot.record(ms, r);
        if (switchViews && ms % 5000 == 2500)
            view = view == View::Dial ? View::Glance : View::Dial;
        pass(view, shown);
        snprintf(when, sizeof(when), "%s at %u ms", view == View::Dial ? "dial" : "glance", static_cast<unsigned>(ms));
        assertPictureIsAFullRepaint(when);
    }
    TEST_ASSERT_EQUAL(16, shot.top());
    TEST_ASSERT_EQUAL_UINT32(30000, shot.spanMs());
    shot.finish(27050, Exit::TargetReached);
    shot.weigh(36.4f);
    pass(view, shown);
    assertPictureIsAFullRepaint("finished");
    const Painted again = pass(view, shown);
    TEST_ASSERT_EQUAL(0, again.boxes);
}

void test_painting_what_changed_equals_a_full_repaint_on_the_dial() { scriptedShot(View::Dial, false); }
void test_painting_what_changed_equals_a_full_repaint_on_the_glance_view() { scriptedShot(View::Glance, false); }
void test_painting_what_changed_equals_a_full_repaint_across_swipes() { scriptedShot(View::Dial, true); }

void test_a_new_sample_paints_only_the_slots_the_hand_crossed() {
    Face &shown = unpainted(View::Dial);
    shot.start(nineBar(28.0f));
    for (uint32_t ms = 0; ms <= 10000; ms += 100) {
        shot.record(ms, reading(9.0f, 2.0f));
        pass(View::Dial, shown);
    }
    const std::unique_ptr<Face> before(new Face(shown));
    shot.record(10100, reading(9.0f, 2.0f));
    const Painted painted = pass(View::Dial, shown);
    int changed = 0, first = RING_SLOTS, last = -1;
    for (int k = 0; k < RING_SLOTS; k++) {
        if (before->slots[k] == shown.slots[k])
            continue;
        changed++;
        first = k < first ? k : first;
        last = k > last ? k : last;
    }
    // 100 ms of a 28 s ring is 1.4 slots: the two of the old hand, the one or two the new hand moved onto, and the
    // slot behind them whose trace the newest sample reaches.
    TEST_ASSERT_TRUE(changed >= 2 && changed <= 6);
    TEST_ASSERT_TRUE(last - first < 6);
    TEST_ASSERT_TRUE(first >= 139 && last <= 146);
    TEST_ASSERT_EQUAL(1, painted.boxes);
    TEST_ASSERT_TRUE(painted.area < 16000); // of 230,400: the box of a thin sliver that runs diagonally
}

void test_a_pass_with_nothing_new_paints_nothing() {
    Face &shown = unpainted(View::Dial);
    shot.start(nineBar(28.0f));
    hold(0, 10000, reading(9.0f, 2.0f));
    shot.finish(10000, Exit::Stopped);
    TEST_ASSERT_EQUAL(1, pass(View::Dial, shown).boxes); // everything
    TEST_ASSERT_EQUAL(0, pass(View::Dial, shown).boxes);
}

void test_the_weight_repaints_only_the_rows_it_moved_through() {
    Face &shown = unpainted(View::Dial);
    shot.start(nineBar(40.0f, 36.0f, 18.0f));
    Reading r = reading(9.0f, 2.0f);
    r.scale = true;
    r.weight = 18.0f;
    hold(0, 10000, r);
    shot.finish(10000, Exit::Stopped); // so that only the weight moves
    pass(View::Dial, shown);
    shot.weigh(19.0f);
    const int before = shown.fillRow;
    const Painted painted = pass(View::Dial, shown);
    TEST_ASSERT_EQUAL(1, painted.boxes);
    TEST_ASSERT_TRUE(before - shown.fillRow >= 5 && before - shown.fillRow <= 7); // a gram is 6 of the disc's 222 rows
    TEST_ASSERT_TRUE(painted.area <= 222L * 9);
    assertPictureIsAFullRepaint("a gram more");
    shot.weigh(12.0f); // and down again: a cup lifted off
    pass(View::Dial, shown);
    assertPictureIsAFullRepaint("a cup lifted");
    shot.weigh(0.0f);
    pass(View::Dial, shown);
    assertPictureIsAFullRepaint("an empty scale");
}

void test_the_end_of_a_shot_repaints_the_control_and_the_plan() {
    Face &shown = unpainted(View::Dial);
    shot.start(nineBar(28.0f));
    hold(0, 10000, reading(9.0f, 2.0f));
    pass(View::Dial, shown);
    TEST_ASSERT_EQUAL_UINT16(C.text, picture[411 * SIZE + 239]);
    shot.finish(10000, Exit::Stopped);
    pass(View::Dial, shown);
    TEST_ASSERT_EQUAL_UINT16(C.stopFill, picture[411 * SIZE + 239]);
    assertPictureIsAFullRepaint("stopped");
}

void test_a_scale_that_connects_mid_shot_repaints_the_centre() {
    Face &shown = unpainted(View::Dial);
    shot.start(nineBar(40.0f, 36.0f, 18.0f));
    Reading r = reading(9.0f, 2.0f);
    hold(0, 5000, r);
    pass(View::Dial, shown);
    r.scale = true;
    r.weight = 9.0f;
    shot.record(5250, r);
    pass(View::Dial, shown);
    TEST_ASSERT_TRUE(shown.cup);
    assertPictureIsAFullRepaint("the scale connected");
    r.scale = false; // and drops out again
    shot.record(5500, r);
    pass(View::Dial, shown);
    TEST_ASSERT_FALSE(shown.cup);
    assertPictureIsAFullRepaint("the scale dropped out");
}

void test_every_ring_pixel_is_painted_by_its_slots_box() {
    // Paint the ring a few slots at a time into a cleared buffer: every pixel of a slot must be in the box the painter
    // looked through, or a repaint would leave it stale, and no other pixel may be touched.
    shot.start(nineBar(28.0f));
    hold(0, 27000, reading(9.0f, 2.0f));
    for (const View view : {View::Dial, View::Glance}) {
        describe(shot, view, face);
        paintAll(reference.data(), face, C);
        std::fill(picture.begin(), picture.end(), static_cast<uint16_t>(0xFFFF));
        int calls = 0;
        auto painted = [&calls](const Box &) { calls++; };
        for (int k = 0; k < RING_SLOTS; k += 7)
            detail::paintSlotRange(picture.data(), face, C, k, k + 7 < RING_SLOTS ? k + 7 : RING_SLOTS, painted);
        const int inner = detail::ringInnerOf(view);
        int wrong = 0;
        for (int y = 0; y < SIZE; y++) {
            for (int x = 0; x < SIZE; x++) {
                const int dx2 = 2 * (x - CENTRE) + 1, dy2 = 2 * (y - CENTRE) + 1;
                const int d4 = dx2 * dx2 + dy2 * dy2;
                const bool ring = d4 >= 4 * inner * inner && d4 < 4 * PANEL_RADIUS * PANEL_RADIUS && slotOf(dx2, dy2) >= 0;
                wrong += picture[y * SIZE + x] != (ring ? reference[y * SIZE + x] : 0xFFFF);
            }
        }
        TEST_ASSERT_EQUAL(0, wrong);
        TEST_ASSERT_TRUE(calls >= 58);
    }
}

void test_scripted_puck_follows_the_target() {
    ScriptedPuck puck;
    Reading r;
    r.temperature = 93.0f;
    r.weight = 5.0f;
    for (uint32_t ms = 0; ms <= 3000; ms += 100)
        puck.step(Controlled::Pressure, 9.0f, ms, r);
    TEST_ASSERT_FLOAT_WITHIN(0.1f, 9.0f, r.pressure);
    TEST_ASSERT_FLOAT_WITHIN(0.1f, 1.3f, r.flow);
    TEST_ASSERT_TRUE(r.controlled == Controlled::Pressure);
    TEST_ASSERT_EQUAL_FLOAT(9.0f, r.target);
    TEST_ASSERT_EQUAL_FLOAT(93.0f, r.temperature); // the rest of the reading is the machine's
    TEST_ASSERT_EQUAL_FLOAT(5.0f, r.weight);
    for (uint32_t ms = 3100; ms <= 6000; ms += 100)
        puck.step(Controlled::Flow, 2.0f, ms, r);
    TEST_ASSERT_FLOAT_WITHIN(0.1f, 2.0f, r.flow);
    TEST_ASSERT_FLOAT_WITHIN(0.1f, 8.0f, r.pressure);
    puck.step(Controlled::Flow, 2.0f, 60000, r); // a pass that came a minute late does not overshoot
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 2.0f, r.flow);
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_margin_is_two_degrees_or_two_per_cent);
    RUN_TEST(test_temperature_is_judged_on_whole_degrees_cut_down);
    RUN_TEST(test_temperature_is_unknown_until_a_reading_arrives);
    RUN_TEST(test_the_first_reading_is_coloured_at_once);
    RUN_TEST(test_a_reading_without_a_target_shows_and_is_not_judged);
    RUN_TEST(test_a_new_colour_shows_after_one_second);
    RUN_TEST(test_a_blip_does_not_change_the_colour);
    RUN_TEST(test_too_hot_is_red_after_one_second);
    RUN_TEST(test_a_change_of_target_holds_the_colour);
    RUN_TEST(test_the_wait_ends_when_the_boiler_arrives);
    RUN_TEST(test_the_wait_is_never_longer_than_thirty_seconds);
    RUN_TEST(test_a_falling_target_is_given_time_too);
    RUN_TEST(test_readings_during_the_wait_are_not_the_shots_lowest);
    RUN_TEST(test_a_finished_shot_keeps_its_lowest_reading);
    RUN_TEST(test_a_shot_that_ran_hot_keeps_its_highest_reading);
    RUN_TEST(test_hot_within_the_margin_is_not_the_worst);
    RUN_TEST(test_scale_steps);
    RUN_TEST(test_scale_starts_from_the_plans_highest_target);
    RUN_TEST(test_scale_grows_when_a_reading_passes_the_top_and_never_shrinks);
    RUN_TEST(test_a_reading_above_every_step_stays_at_sixteen);
    RUN_TEST(test_the_screen_says_the_scale_grew_for_two_seconds);
    RUN_TEST(test_the_wipe_takes_three_quarters_of_a_second);
    RUN_TEST(test_growth_in_the_first_half_second_is_not_announced);
    RUN_TEST(test_the_ring_spans_the_profiles_time);
    RUN_TEST(test_a_shot_that_outruns_its_profile_adds_ten_seconds_at_a_time);
    RUN_TEST(test_a_shot_that_ends_early_keeps_its_span);
    RUN_TEST(test_a_late_pass_fills_the_samples_it_missed);
    RUN_TEST(test_a_sample_is_the_latest_reading_of_its_quarter_second);
    RUN_TEST(test_the_picture_stops_at_ten_minutes_and_the_numbers_go_on);
    RUN_TEST(test_past_ten_minutes_the_temperature_and_the_averages_go_on);
    RUN_TEST(test_a_scale_that_grows_near_ten_minutes_is_said_for_two_seconds);
    RUN_TEST(test_nothing_is_recorded_after_the_finish);
    RUN_TEST(test_a_new_shot_keeps_nothing_of_the_last);
    RUN_TEST(test_later_phases_follow_the_real_start_of_the_current_one);
    RUN_TEST(test_a_phase_that_overruns_pushes_the_later_ones);
    RUN_TEST(test_the_plan_ahead_is_each_phases_target);
    RUN_TEST(test_a_phase_that_takes_its_target_from_a_reading_plans_what_is_applied);
    RUN_TEST(test_phases_past_the_sixteenth_are_the_sixteenth);
    RUN_TEST(test_peak_and_the_average_flow_under_pressure);
    RUN_TEST(test_average_flow_of_a_shot_that_never_built_pressure);
    RUN_TEST(test_averages_count_each_quarter_second_once);
    RUN_TEST(test_weight_shows_only_with_a_scale);
    RUN_TEST(test_the_fill_is_full_at_the_target_weight);
    RUN_TEST(test_a_scale_without_a_weight_target_has_a_number_and_no_fill);
    RUN_TEST(test_the_weight_follows_the_scale_after_the_pump_stops);
    RUN_TEST(test_a_shot_without_a_scale_is_not_weighed_afterwards);
    RUN_TEST(test_text_writer);
    RUN_TEST(test_the_centre_without_a_scale);
    RUN_TEST(test_the_centre_with_a_scale);
    RUN_TEST(test_a_flow_phase_captions_the_flow);
    RUN_TEST(test_a_pump_by_power_has_plain_captions);
    RUN_TEST(test_the_ring_that_grew_is_in_the_caption);
    RUN_TEST(test_no_pressure_is_said_after_eight_seconds);
    RUN_TEST(test_the_patience_is_counted_from_the_phases_start);
    RUN_TEST(test_a_low_target_is_not_a_shortfall);
    RUN_TEST(test_a_shortfall_is_said_before_a_scale_change);
    RUN_TEST(test_the_finished_centre_without_a_scale);
    RUN_TEST(test_the_finished_centre_with_a_scale);
    RUN_TEST(test_a_profile_without_a_dose_has_no_ratio);
    RUN_TEST(test_the_finished_screen_says_how_the_shot_ended);
    RUN_TEST(test_a_shot_that_built_no_pressure_says_so);
    RUN_TEST(test_a_short_stop_is_not_a_shot_without_pressure);
    RUN_TEST(test_the_temperature_colour_reaches_the_readout);
    RUN_TEST(test_edge_table_is_the_sine);
    RUN_TEST(test_every_pixel_has_one_slot_and_it_is_the_angles);
    RUN_TEST(test_the_ring_runs_from_seven_to_five);
    RUN_TEST(test_the_hand_is_at_twelve_halfway_through);
    RUN_TEST(test_a_finished_shot_has_no_hand);
    RUN_TEST(test_time_band_is_done_planned_and_beyond);
    RUN_TEST(test_time_band_has_a_gap_every_ten_seconds);
    RUN_TEST(test_every_second_phase_is_a_shade_darker);
    RUN_TEST(test_time_still_allowed_is_dimmer_when_weight_ends_the_shot);
    RUN_TEST(test_a_finished_shots_time_band_has_no_plan);
    RUN_TEST(test_half_scale_fills_half_the_band);
    RUN_TEST(test_the_bands_ahead_of_the_hand_are_empty_but_for_their_lines);
    RUN_TEST(test_the_first_slot_is_the_value_axis);
    RUN_TEST(test_a_reading_of_zero_keeps_its_edge);
    RUN_TEST(test_a_reading_over_the_top_is_drawn_just_past_full_scale);
    RUN_TEST(test_a_steep_rise_is_a_joined_edge);
    RUN_TEST(test_a_slot_between_two_samples_is_on_the_line_between_them);
    RUN_TEST(test_the_glance_view_has_no_bands);
    RUN_TEST(test_a_missed_target_is_dashes_at_its_value);
    RUN_TEST(test_no_dashes_where_the_shot_is_on_target);
    RUN_TEST(test_an_overshot_target_is_drawn_over_the_fill);
    RUN_TEST(test_the_target_behind_the_hand_is_the_one_applied);
    RUN_TEST(test_the_plan_ahead_is_dashes_in_the_band_each_phase_controls);
    RUN_TEST(test_a_phase_that_ends_early_moves_the_next_ones_dashes_and_line);
    RUN_TEST(test_a_planned_phase_start_goes_when_the_shot_ends_before_it);
    RUN_TEST(test_after_a_rescale_the_trace_is_drawn_to_the_new_top);
    RUN_TEST(test_the_rings_last_slot_is_on_the_new_scale_too);
    RUN_TEST(test_the_wipe_redraws_from_the_rings_start_to_the_hand);
    RUN_TEST(test_the_centre_fills_to_the_weight);
    RUN_TEST(test_the_centre_is_empty_without_a_scale_or_a_weight_target);
    RUN_TEST(test_an_empty_cup_has_its_rim);
    RUN_TEST(test_the_stop_control_has_a_square_while_the_shot_runs);
    RUN_TEST(test_the_stop_control_lies_over_the_glance_views_cup);
    RUN_TEST(test_two_dots_say_which_view_is_shown);
    RUN_TEST(test_outside_the_panel_is_black_and_the_gap_is_background);
    RUN_TEST(test_palette_is_mixed_from_the_theme);
    RUN_TEST(test_painting_what_changed_equals_a_full_repaint_on_the_dial);
    RUN_TEST(test_painting_what_changed_equals_a_full_repaint_on_the_glance_view);
    RUN_TEST(test_painting_what_changed_equals_a_full_repaint_across_swipes);
    RUN_TEST(test_a_new_sample_paints_only_the_slots_the_hand_crossed);
    RUN_TEST(test_a_pass_with_nothing_new_paints_nothing);
    RUN_TEST(test_the_weight_repaints_only_the_rows_it_moved_through);
    RUN_TEST(test_the_end_of_a_shot_repaints_the_control_and_the_plan);
    RUN_TEST(test_a_scale_that_connects_mid_shot_repaints_the_centre);
    RUN_TEST(test_every_ring_pixel_is_painted_by_its_slots_box);
    RUN_TEST(test_scripted_puck_follows_the_target);
    return UNITY_END();
}
