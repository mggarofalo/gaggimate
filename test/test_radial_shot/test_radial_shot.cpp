// Unit tests: the radial shot view's picture, down to the pixels (openspec/specs/shot-view/spec.md).
// Host-side, no ESP32/Arduino/LVGL runtime — pio test -e native -f test_radial_shot.

#include <unity.h>

#include <cmath>
#include <cstring>
#include <vector>

#include "display/ui/default/RadialShotModel.h"

using namespace radial_shot;

namespace {

constexpr double PI = 3.14159265358979323846;

// Eight distinct pixel values, so a test can say which rule coloured a pixel.
const Palette COLOURS = {1, 2, 3, 4, 5, 6, 7, 8};
constexpr uint16_t BACKGROUND = 1, TEXT = 2, MID = 3, FAINT = 4, PRESSURE = 5, PRESSURE_GHOST = 6, FLOW = 7, FLOW_GHOST = 8;

std::vector<uint16_t> picture(SIZE *SIZE);
std::vector<uint16_t> reference(SIZE *SIZE);

void repaint(const Shot &shot, std::vector<uint16_t> &buffer) {
    fill(buffer.data(), COLOURS.background);
    paint(buffer.data(), shot, COLOURS, {0, SLOTS});
}

// The pixel that holds the point at `degrees` clockwise from 12 o'clock and `radius` from the centre.
uint16_t at(const std::vector<uint16_t> &buffer, double degrees, double radius) {
    const double angle = degrees * PI / 180.0;
    const int x = static_cast<int>(std::floor(CENTRE + radius * std::sin(angle)));
    const int y = static_cast<int>(std::floor(CENTRE - radius * std::cos(angle)));
    return buffer[y * SIZE + x];
}

// The angle of the middle of the sample that starts `seconds` into the shot.
double angleOf(const Shot &shot, double seconds) { return (seconds * 1000.0 + SAMPLE_MS / 2.0) * 360.0 / shot.periodMs(); }

int count(const std::vector<uint16_t> &buffer, uint16_t colour) {
    int found = 0;
    for (const uint16_t pixel : buffer)
        found += pixel == colour;
    return found;
}

PlanPhase phase(uint32_t seconds, Controlled controlled = Controlled::None, float target = 0.0f) {
    PlanPhase planPhase;
    planPhase.durationMs = seconds * 1000;
    planPhase.controlled = controlled;
    planPhase.target = target;
    return planPhase;
}

Reading reading(float pressure, float flow, Controlled controlled = Controlled::None, float target = 0.0f) {
    Reading value;
    value.pressure = pressure;
    value.flow = flow;
    value.controlled = controlled;
    value.target = target;
    return value;
}

// A shot of one phase at 9 bar, planned at `seconds`.
void startNineBar(Shot &shot, uint32_t seconds) {
    const PlanPhase plan[] = {phase(seconds, Controlled::Pressure, 9.0f)};
    shot.start(plan, 1);
}

} // namespace

void setUp() {}
void tearDown() {}

// --- The slots ---------------------------------------------------------------------------------------------------

void test_the_edge_table_is_the_sine() {
    for (int k = 0; k <= QUADRANT_SLOTS; k++) {
        const long expected = std::lround(std::sin(k * 0.75 * PI / 180.0) * 32768.0);
        TEST_ASSERT_INT_WITHIN(1, expected, detail::EDGES.sin[k]);
    }
    TEST_ASSERT_EQUAL(0, detail::EDGES.sin[0]);
    TEST_ASSERT_EQUAL(32768, detail::EDGES.sin[QUADRANT_SLOTS]);
}

// Every pixel gets the slot its angle says, except a pixel whose centre is within a hundredth of a degree of an edge,
// where the fixed-point table may round the other way.
void test_every_pixel_has_the_slot_of_its_angle() {
    for (int y = 0; y < SIZE; y++) {
        for (int x = 0; x < SIZE; x++) {
            const int dx2 = 2 * (x - CENTRE) + 1, dy2 = 2 * (y - CENTRE) + 1;
            const int slot = slotOf(dx2, dy2);
            TEST_ASSERT_TRUE(slot >= 0 && slot < SLOTS);
            double degrees = std::atan2(static_cast<double>(dx2), static_cast<double>(-dy2)) * 180.0 / PI;
            if (degrees < 0)
                degrees += 360.0;
            const int expected = static_cast<int>(degrees / 0.75) % SLOTS;
            if (slot != expected) {
                const double toEdge = std::fabs(degrees / 0.75 - std::round(degrees / 0.75)) * 0.75;
                TEST_ASSERT_TRUE_MESSAGE(toEdge < 0.01, "a pixel well inside a slot got another slot");
            }
        }
    }
}

void test_the_axes_are_slot_edges() {
    TEST_ASSERT_EQUAL(0, slotOf(1, -201));    // just right of 12 o'clock
    TEST_ASSERT_EQUAL(119, slotOf(201, -1));  // just above 3 o'clock
    TEST_ASSERT_EQUAL(120, slotOf(201, 1));   // just below it
    TEST_ASSERT_EQUAL(240, slotOf(-1, 201));  // just left of 6 o'clock
    TEST_ASSERT_EQUAL(360, slotOf(-201, -1)); // just above 9 o'clock
    TEST_ASSERT_EQUAL(479, slotOf(-1, -201)); // just left of 12 o'clock
}

// The box of a slot holds every dial pixel of that slot.
void test_a_slot_s_box_holds_its_pixels() {
    std::vector<Box> boxes(SLOTS);
    for (int slot = 0; slot < SLOTS; slot++)
        boxes[slot] = boxOfSlots({slot, slot + 1});
    for (int y = 0; y < SIZE; y++) {
        for (int x = 0; x < SIZE; x++) {
            const int dx2 = 2 * (x - CENTRE) + 1, dy2 = 2 * (y - CENTRE) + 1;
            const int d2 = dx2 * dx2 + dy2 * dy2;
            if (d2 < 4 * DIAL_INNER * DIAL_INNER || d2 >= 4 * DIAL_OUTER * DIAL_OUTER)
                continue;
            const Box &box = boxes[slotOf(dx2, dy2)];
            TEST_ASSERT_TRUE(x >= box.x1 && x <= box.x2 && y >= box.y1 && y <= box.y2);
        }
    }
}

// What LVGL is asked to redraw for one sample: two slots on the 60 s dial, one on the 120 s dial. Near an axis the
// box is long and thin (the ring's depth by a few pixels); on a diagonal it is nearly square.
void test_a_sample_s_box_is_small() {
    int longest = 0, largest = 0;
    for (int slot = 0; slot < SLOTS; slot++) {
        for (int slots = 1; slots <= 2 && slot + slots <= SLOTS; slots++) {
            const Box box = boxOfSlots({slot, slot + slots});
            longest = box.width() > longest ? box.width() : longest;
            longest = box.height() > longest ? box.height() : longest;
            largest = box.width() * box.height() > largest ? box.width() * box.height() : largest;
        }
    }
    TEST_ASSERT_LESS_OR_EQUAL(150, longest);
    TEST_ASSERT_LESS_OR_EQUAL(12000, largest);
}

void test_boxes_of_nothing_and_of_everything() {
    TEST_ASSERT_TRUE(boxOfSlots({5, 5}).empty());
    TEST_ASSERT_TRUE(boxOfSlots({9, 3}).empty());
    const Box all = boxOfSlots({0, SLOTS});
    TEST_ASSERT_LESS_OR_EQUAL(CENTRE - DIAL_OUTER, all.x1);
    TEST_ASSERT_LESS_OR_EQUAL(CENTRE - DIAL_OUTER, all.y1);
    TEST_ASSERT_GREATER_OR_EQUAL(CENTRE + DIAL_OUTER - 1, all.x2);
    TEST_ASSERT_GREATER_OR_EQUAL(CENTRE + DIAL_OUTER - 1, all.y2);
    const Box clamped = boxOfSlots({-10, SLOTS + 10});
    TEST_ASSERT_EQUAL(all.x1, clamped.x1);
    TEST_ASSERT_EQUAL(all.y2, clamped.y2);
}

// --- Time is the angle ---------------------------------------------------------------------------------------------

void test_an_ordinary_shot_ends_at_168_degrees() {
    Shot shot;
    startNineBar(shot, 28);
    TEST_ASSERT_EQUAL_UINT32(BASE_PERIOD_MS, shot.periodMs());
    shot.record(28000, reading(9.0f, 2.0f, Controlled::Pressure, 9.0f));
    TEST_ASSERT_EQUAL(112, shot.samples());
    repaint(shot, picture);
    TEST_ASSERT_EQUAL(TEXT, at(picture, 167.0, 218));       // the rim is bright up to the head
    TEST_ASSERT_EQUAL(FAINT, at(picture, 169.0, 218));      // and faint past it: the plan ends here too
    TEST_ASSERT_EQUAL(PRESSURE, at(picture, 167.0, 150));   // the ring is filled up to the head
    TEST_ASSERT_EQUAL(BACKGROUND, at(picture, 169.0, 150)); // and empty past it
}

void test_a_long_profile_starts_on_the_120_s_dial() {
    Shot shot;
    startNineBar(shot, 95);
    TEST_ASSERT_EQUAL_UINT32(LONG_PERIOD_MS, shot.periodMs());
    const SlotRange drawn = shot.record(95000, reading(9.0f, 2.0f, Controlled::Pressure, 9.0f));
    TEST_ASSERT_EQUAL(0, drawn.from);
    TEST_ASSERT_EQUAL(380, drawn.to); // no rescale: only the new samples
    repaint(shot, picture);
    TEST_ASSERT_EQUAL(TEXT, at(picture, 284.0, 218));
    TEST_ASSERT_EQUAL(FAINT, at(picture, 286.0, 218));
}

void test_a_shot_that_overruns_rescales_once() {
    Shot shot;
    startNineBar(shot, 28);
    const Reading steady = reading(9.0f, 2.0f, Controlled::Pressure, 9.0f);
    shot.record(60000, steady);
    TEST_ASSERT_EQUAL_UINT32(BASE_PERIOD_MS, shot.periodMs()); // 60 s exactly still fits the circle
    TEST_ASSERT_EQUAL(240, shot.samples());
    const SlotRange drawn = shot.record(60250, steady);
    TEST_ASSERT_EQUAL_UINT32(LONG_PERIOD_MS, shot.periodMs());
    TEST_ASSERT_EQUAL(0, drawn.from); // everything is redrawn
    TEST_ASSERT_EQUAL(SLOTS, drawn.to);
    repaint(shot, picture);
    TEST_ASSERT_EQUAL(PRESSURE, at(picture, 179.0, 150)); // the first minute is the first half of the circle
    TEST_ASSERT_EQUAL(BACKGROUND, at(picture, 183.0, 150));
    shot.record(90000, steady);
    TEST_ASSERT_EQUAL_UINT32(LONG_PERIOD_MS, shot.periodMs()); // and it never goes back
    repaint(shot, picture);
    TEST_ASSERT_EQUAL(PRESSURE, at(picture, 269.0, 150)); // 90 s is 9 o'clock
    TEST_ASSERT_EQUAL(BACKGROUND, at(picture, 271.0, 150));
}

void test_nothing_is_drawn_past_120_s() {
    Shot shot;
    startNineBar(shot, 28);
    const Reading steady = reading(9.0f, 2.0f);
    shot.record(130000, steady);
    TEST_ASSERT_EQUAL(MAX_SAMPLES, shot.samples());
    TEST_ASSERT_TRUE(shot.record(131000, steady).empty());
    TEST_ASSERT_EQUAL(MAX_SAMPLES, shot.samples());
}

// --- Samples are placed by elapsed time -----------------------------------------------------------------------------

void test_a_late_pass_fills_the_gap_with_its_reading() {
    Shot shot;
    startNineBar(shot, 28);
    shot.record(1000, reading(3.0f, 1.0f));
    TEST_ASSERT_EQUAL(4, shot.samples());
    const SlotRange drawn = shot.record(1700, reading(9.0f, 1.0f)); // nothing ran for 700 ms
    TEST_ASSERT_EQUAL(6, shot.samples());                           // the samples that ended by 1.5 s
    TEST_ASSERT_EQUAL(8, drawn.from);
    TEST_ASSERT_EQUAL(12, drawn.to);
    repaint(shot, picture);
    TEST_ASSERT_EQUAL(PRESSURE, at(picture, angleOf(shot, 0.75), 150)); // 3 bar reaches 152
    TEST_ASSERT_EQUAL(BACKGROUND, at(picture, angleOf(shot, 0.75), 160));
    TEST_ASSERT_EQUAL(PRESSURE, at(picture, angleOf(shot, 1.0), 180)); // the two late samples have 9 bar
    TEST_ASSERT_EQUAL(PRESSURE, at(picture, angleOf(shot, 1.25), 180));
    TEST_ASSERT_EQUAL(PRESSURE_GHOST, at(picture, angleOf(shot, 1.5), 140)); // 1.5 to 1.75 s has not ended: still the plan
}

void test_a_pass_inside_the_same_sample_draws_nothing() {
    Shot shot;
    startNineBar(shot, 28);
    TEST_ASSERT_TRUE(shot.record(200, reading(9.0f, 2.0f)).empty()); // the first sample has not ended
    TEST_ASSERT_FALSE(shot.record(250, reading(9.0f, 2.0f)).empty());
    TEST_ASSERT_TRUE(shot.record(400, reading(9.0f, 2.0f)).empty());
}

void test_nothing_is_recorded_before_a_start_or_after_the_end() {
    Shot shot;
    TEST_ASSERT_TRUE(shot.record(5000, reading(9.0f, 2.0f)).empty());
    TEST_ASSERT_TRUE(shot.phaseChanged(1, 1000).empty());
    TEST_ASSERT_TRUE(shot.finish().empty());
    startNineBar(shot, 28);
    shot.record(5000, reading(9.0f, 2.0f));
    shot.finish();
    TEST_ASSERT_FALSE(shot.running());
    TEST_ASSERT_TRUE(shot.record(9000, reading(9.0f, 2.0f)).empty());
    TEST_ASSERT_EQUAL(20, shot.samples());
}

// --- Two rings on fixed scales --------------------------------------------------------------------------------------

void test_nine_bar_and_two_ml_per_second() {
    Shot shot;
    shot.start(nullptr, 0);
    shot.record(10000, reading(9.0f, 2.0f));
    repaint(shot, picture);
    const double angle = angleOf(shot, 5.0);
    TEST_ASSERT_EQUAL(FAINT, at(picture, angle, 91.5)); // the flow ring's baseline
    TEST_ASSERT_EQUAL(FLOW, at(picture, angle, 93.5));
    TEST_ASSERT_EQUAL(FLOW, at(picture, angle, 102.5)); // 92 + 6 * 2 = 104
    TEST_ASSERT_EQUAL(BACKGROUND, at(picture, angle, 105.5));
    TEST_ASSERT_EQUAL(BACKGROUND, at(picture, angle, 131));
    TEST_ASSERT_EQUAL(FAINT, at(picture, angle, 133.5)); // the pressure ring's baseline
    TEST_ASSERT_EQUAL(PRESSURE, at(picture, angle, 135.5));
    TEST_ASSERT_EQUAL(PRESSURE, at(picture, angle, 186.5)); // 134 + 6 * 9 = 188
    TEST_ASSERT_EQUAL(BACKGROUND, at(picture, angle, 189.5));
}

void test_values_beyond_the_scale_stop_at_the_ring_s_edge() {
    Shot shot;
    shot.start(nullptr, 0);
    shot.record(10000, reading(14.0f, 9.0f));
    repaint(shot, picture);
    const double angle = angleOf(shot, 5.0);
    TEST_ASSERT_EQUAL(FLOW, at(picture, angle, 126.5));
    TEST_ASSERT_EQUAL(BACKGROUND, at(picture, angle, 129.5));
    TEST_ASSERT_EQUAL(PRESSURE, at(picture, angle, 204.5));
    TEST_ASSERT_EQUAL(BACKGROUND, at(picture, angle, 207.5));
    TEST_ASSERT_EQUAL(BACKGROUND, at(picture, angle, 212.5));
}

void test_a_reading_that_is_not_a_number_draws_nothing() {
    Shot shot;
    shot.start(nullptr, 0);
    shot.record(10000, reading(NAN, -3.0f, Controlled::Pressure, NAN));
    repaint(shot, picture);
    TEST_ASSERT_EQUAL(0, count(picture, PRESSURE));
    TEST_ASSERT_EQUAL(0, count(picture, FLOW));
    TEST_ASSERT_EQUAL(0, count(picture, PRESSURE_GHOST));
    TEST_ASSERT_EQUAL_FLOAT(0.0f, shot.peakPressure());
    TEST_ASSERT_EQUAL_FLOAT(0.0f, shot.averageFlow());
}

// --- The applied target ---------------------------------------------------------------------------------------------

void test_on_target_the_fill_covers_the_track() {
    Shot shot;
    startNineBar(shot, 28);
    shot.record(10000, reading(9.0f, 2.0f, Controlled::Pressure, 9.0f));
    repaint(shot, picture);
    const double angle = angleOf(shot, 5.0);
    TEST_ASSERT_EQUAL(PRESSURE, at(picture, angle, 186.5));
    TEST_ASSERT_EQUAL(BACKGROUND, at(picture, angle, 189.5));
    for (double probe = 0.5; probe < 10.0; probe += 0.5) // no dim track shows behind the head
        for (double radius = 135.5; radius < 206; radius += 1.0)
            TEST_ASSERT_NOT_EQUAL(PRESSURE_GHOST, at(picture, angleOf(shot, probe - 0.25), radius));
}

void test_short_of_target_the_track_shows_above_the_fill() {
    Shot shot;
    startNineBar(shot, 28);
    shot.record(10000, reading(5.0f, 2.0f, Controlled::Pressure, 9.0f));
    repaint(shot, picture);
    const double angle = angleOf(shot, 5.0);
    TEST_ASSERT_EQUAL(PRESSURE, at(picture, angle, 162.5)); // 134 + 6 * 5 = 164
    TEST_ASSERT_EQUAL(PRESSURE_GHOST, at(picture, angle, 165.5));
    TEST_ASSERT_EQUAL(PRESSURE_GHOST, at(picture, angle, 186.5));
    TEST_ASSERT_EQUAL(BACKGROUND, at(picture, angle, 189.5));
    TEST_ASSERT_EQUAL(0, count(picture, FLOW_GHOST)); // only the controlled quantity has a track
}

void test_a_flow_controlled_phase_has_its_track_in_the_flow_ring() {
    Shot shot;
    const PlanPhase plan[] = {phase(10, Controlled::Flow, 4.0f)};
    shot.start(plan, 1);
    shot.record(5000, reading(2.0f, 1.0f, Controlled::Flow, 4.0f));
    repaint(shot, picture);
    const double angle = angleOf(shot, 2.0);
    TEST_ASSERT_EQUAL(FLOW, at(picture, angle, 96.5)); // 1 ml/s reaches 98
    TEST_ASSERT_EQUAL(FLOW_GHOST, at(picture, angle, 99.5));
    TEST_ASSERT_EQUAL(FLOW_GHOST, at(picture, angle, 114.5)); // 4 ml/s reaches 116
    TEST_ASSERT_EQUAL(BACKGROUND, at(picture, angle, 117.5));
    TEST_ASSERT_EQUAL(0, count(picture, PRESSURE_GHOST));
}

void test_a_simple_profile_has_no_track() {
    Shot shot;
    const PlanPhase plan[] = {phase(28)};
    shot.start(plan, 1);
    shot.record(10000, reading(9.0f, 2.0f));
    repaint(shot, picture);
    TEST_ASSERT_EQUAL(0, count(picture, PRESSURE_GHOST));
    TEST_ASSERT_EQUAL(0, count(picture, FLOW_GHOST));
    TEST_ASSERT_GREATER_THAN(0, count(picture, PRESSURE));
    TEST_ASSERT_EQUAL(MID, at(picture, angleOf(shot, 21.0), 218)); // the rim still shows the planned time
}

// --- The plan ahead -------------------------------------------------------------------------------------------------

void test_the_plan_is_drawn_ahead_of_the_head() {
    Shot shot;
    const PlanPhase plan[] = {phase(20, Controlled::Pressure, 9.0f), phase(12, Controlled::Pressure, 6.0f)};
    shot.start(plan, 2);
    shot.record(5000, reading(9.0f, 2.0f, Controlled::Pressure, 9.0f));
    repaint(shot, picture);
    TEST_ASSERT_EQUAL(PRESSURE_GHOST, at(picture, angleOf(shot, 10.0), 186.5)); // 9 bar to the end of the phase
    TEST_ASSERT_EQUAL(BACKGROUND, at(picture, angleOf(shot, 10.0), 189.5));
    TEST_ASSERT_EQUAL(PRESSURE_GHOST, at(picture, angleOf(shot, 19.5), 186.5));
    TEST_ASSERT_EQUAL(PRESSURE_GHOST, at(picture, angleOf(shot, 20.25), 168.5)); // then 6 bar: 134 + 36 = 170
    TEST_ASSERT_EQUAL(BACKGROUND, at(picture, angleOf(shot, 20.25), 171.5));
    TEST_ASSERT_EQUAL(PRESSURE_GHOST, at(picture, angleOf(shot, 31.5), 168.5));
    TEST_ASSERT_EQUAL(BACKGROUND, at(picture, angleOf(shot, 32.25), 150)); // the plan ends at 32 s
    TEST_ASSERT_EQUAL(MID, at(picture, angleOf(shot, 31.5), 218));
    TEST_ASSERT_EQUAL(FAINT, at(picture, angleOf(shot, 32.25), 218));
    TEST_ASSERT_EQUAL(TEXT, at(picture, 0.4, 229));         // the first phase began at 12 o'clock
    TEST_ASSERT_EQUAL(MID, at(picture, 120.4, 229));        // the second is planned at 20 s
    TEST_ASSERT_EQUAL(BACKGROUND, at(picture, 121.2, 229)); // a pip is one slot wide
}

void test_a_phase_that_ends_early_moves_the_plan() {
    Shot shot;
    const PlanPhase plan[] = {phase(10, Controlled::Flow, 2.0f), phase(20, Controlled::Pressure, 9.0f),
                              phase(12, Controlled::Pressure, 6.0f)};
    shot.start(plan, 3);
    shot.record(6000, reading(3.0f, 2.0f, Controlled::Flow, 2.0f));
    repaint(shot, picture);
    TEST_ASSERT_EQUAL(MID, at(picture, 60.4, 229)); // the second phase is planned at 10 s
    const SlotRange ahead = shot.phaseChanged(1, 6000);
    TEST_ASSERT_EQUAL(48, ahead.from); // from the head
    TEST_ASSERT_EQUAL(336, ahead.to);  // to the 42 s the plan ended at before it moved
    TEST_ASSERT_EQUAL(1, shot.phaseIndex());
    repaint(shot, picture);
    TEST_ASSERT_EQUAL(PRESSURE_GHOST, at(picture, angleOf(shot, 6.0), 186.5)); // 9 bar from 6 s
    TEST_ASSERT_EQUAL(BACKGROUND, at(picture, angleOf(shot, 6.0), 100));       // and no flow track
    TEST_ASSERT_EQUAL(MID, at(picture, 36.4, 229));                            // the phase began at 6 s: not yet drawn bright
    TEST_ASSERT_EQUAL(BACKGROUND, at(picture, 60.4, 229));                     // the old planned pip is gone
    TEST_ASSERT_EQUAL(PRESSURE_GHOST, at(picture, angleOf(shot, 25.5), 186.5));
    TEST_ASSERT_EQUAL(BACKGROUND, at(picture, angleOf(shot, 26.25), 175)); // the third phase is 4 s earlier: 26 s
    TEST_ASSERT_EQUAL(PRESSURE_GHOST, at(picture, angleOf(shot, 26.25), 168.5));
    TEST_ASSERT_EQUAL(MID, at(picture, 156.4, 229));
    TEST_ASSERT_EQUAL(FAINT, at(picture, angleOf(shot, 38.25), 218)); // and the planned end is 38 s
    shot.record(6250, reading(5.0f, 2.0f, Controlled::Pressure, 9.0f));
    repaint(shot, picture);
    TEST_ASSERT_EQUAL(TEXT, at(picture, 36.4, 229)); // the pip where the phase really began
}

void test_a_phase_that_runs_long_moves_the_plan_later() {
    Shot shot;
    const PlanPhase plan[] = {phase(10, Controlled::Pressure, 3.0f), phase(20, Controlled::Pressure, 9.0f)};
    shot.start(plan, 2);
    const Reading low = reading(3.0f, 2.0f, Controlled::Pressure, 3.0f);
    shot.record(14000, low); // a weight-stopped standard phase runs past its duration
    repaint(shot, picture);
    TEST_ASSERT_EQUAL(TEXT, at(picture, angleOf(shot, 13.0), 218));
    TEST_ASSERT_EQUAL(PRESSURE_GHOST, at(picture, angleOf(shot, 15.0), 186.5)); // the old plan still stands ahead
    shot.phaseChanged(1, 14000);
    repaint(shot, picture);
    TEST_ASSERT_EQUAL(PRESSURE_GHOST, at(picture, angleOf(shot, 33.5), 186.5));
    TEST_ASSERT_EQUAL(BACKGROUND, at(picture, angleOf(shot, 34.25), 150)); // 14 + 20
}

void test_a_later_phase_without_a_known_target_has_no_track() {
    Shot shot;
    const PlanPhase plan[] = {phase(10, Controlled::Pressure, 9.0f), phase(10, Controlled::Pressure, -1.0f),
                              phase(10, Controlled::Pressure, 0.0f), phase(10)};
    shot.start(plan, 4);
    repaint(shot, picture);
    TEST_ASSERT_EQUAL(PRESSURE_GHOST, at(picture, angleOf(shot, 5.0), 150));
    TEST_ASSERT_EQUAL(BACKGROUND, at(picture, angleOf(shot, 15.0), 150));
    TEST_ASSERT_EQUAL(BACKGROUND, at(picture, angleOf(shot, 25.0), 150));
    TEST_ASSERT_EQUAL(BACKGROUND, at(picture, angleOf(shot, 35.0), 150));
    TEST_ASSERT_EQUAL(MID, at(picture, angleOf(shot, 36.0), 218)); // but the time is planned
}

void test_phases_past_the_limit_are_left_out() {
    Shot shot;
    std::vector<PlanPhase> plan(MAX_PLAN_PHASES + 4, phase(2, Controlled::Pressure, 9.0f));
    shot.start(plan.data(), plan.size());
    TEST_ASSERT_EQUAL_UINT32(BASE_PERIOD_MS, shot.periodMs()); // 16 phases of 2 s
    repaint(shot, picture);
    TEST_ASSERT_EQUAL(PRESSURE_GHOST, at(picture, angleOf(shot, 31.0), 150));
    TEST_ASSERT_EQUAL(BACKGROUND, at(picture, angleOf(shot, 33.0), 150));
    // A phase it does not know: no plan. What changed reaches the pip of the phase that began at 40 s.
    TEST_ASSERT_EQUAL(322, shot.phaseChanged(MAX_PLAN_PHASES + 2, 40000).to);
    repaint(shot, picture);
    TEST_ASSERT_EQUAL(0, count(picture, PRESSURE_GHOST));
}

// --- A finished shot ------------------------------------------------------------------------------------------------

void test_a_finished_shot_shows_only_what_happened() {
    Shot shot;
    const PlanPhase plan[] = {phase(20, Controlled::Pressure, 9.0f), phase(20, Controlled::Pressure, 6.0f)};
    shot.start(plan, 2);
    shot.record(20000, reading(9.0f, 2.0f, Controlled::Pressure, 9.0f));
    shot.phaseChanged(1, 20000);
    shot.record(31000, reading(5.0f, 2.5f, Controlled::Pressure, 6.0f));
    repaint(shot, picture);
    TEST_ASSERT_EQUAL(PRESSURE_GHOST, at(picture, angleOf(shot, 35.0), 150));
    TEST_ASSERT_EQUAL(MID, at(picture, angleOf(shot, 36.0), 218));
    const SlotRange cleared = shot.finish(); // stopped on weight at 31 s of a planned 40
    TEST_ASSERT_EQUAL(248, cleared.from);
    TEST_ASSERT_EQUAL(320, cleared.to);
    repaint(shot, picture);
    TEST_ASSERT_EQUAL(0, count(picture, MID)); // nothing planned is left, on the rim or as a pip
    for (double seconds = 31.0; seconds < 60.0; seconds += 0.25)
        for (double radius = 93.5; radius < 206; radius += 2.0)
            if (radius < 131 || radius > 134.5)
                TEST_ASSERT_EQUAL(BACKGROUND, at(picture, angleOf(shot, seconds), radius));
    TEST_ASSERT_EQUAL(PRESSURE, at(picture, angleOf(shot, 10.0), 186.5)); // what happened stays
    TEST_ASSERT_EQUAL(PRESSURE_GHOST, at(picture, angleOf(shot, 25.0), 168.5));
    TEST_ASSERT_EQUAL(TEXT, at(picture, angleOf(shot, 30.5), 218));
    TEST_ASSERT_EQUAL(TEXT, at(picture, 120.4, 229));
}

void test_peak_pressure_and_average_flow() {
    Shot shot;
    shot.start(nullptr, 0);
    shot.record(10000, reading(4.0f, 3.0f));
    shot.record(20000, reading(9.2f, 2.0f));
    shot.record(30000, reading(6.0f, 1.0f));
    TEST_ASSERT_EQUAL_FLOAT(9.2f, shot.peakPressure());
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 2.0f, shot.averageFlow());
    shot.finish();
    TEST_ASSERT_EQUAL_FLOAT(9.2f, shot.peakPressure()); // the summary outlives the shot
    startNineBar(shot, 28);
    TEST_ASSERT_EQUAL_FLOAT(0.0f, shot.peakPressure()); // and a new shot starts clean
    TEST_ASSERT_EQUAL(0, shot.samples());
}

// --- The rim --------------------------------------------------------------------------------------------------------

// The colour of the rim track in each slot, read in the middle of the slot.
static int rimSlots(const std::vector<uint16_t> &buffer, uint16_t colour, int fromSlot, int toSlot) {
    int found = 0;
    for (int slot = fromSlot; slot < toSlot; slot++)
        found += at(buffer, (slot + 0.5) * 0.75, 218) == colour;
    return found;
}

void test_thirty_seconds_is_six_o_clock_with_six_gaps() {
    Shot shot;
    startNineBar(shot, 40);
    shot.record(30000, reading(9.0f, 2.0f, Controlled::Pressure, 9.0f));
    repaint(shot, picture);
    TEST_ASSERT_EQUAL(TEXT, at(picture, 179.0, 218));
    TEST_ASSERT_EQUAL(MID, at(picture, 181.0, 218));
    TEST_ASSERT_EQUAL(6, rimSlots(picture, BACKGROUND, 0, 240));    // 0, 5, 10, 15, 20 and 25 s
    TEST_ASSERT_EQUAL(234, rimSlots(picture, TEXT, 0, 240));        // the rest of the first half is bright
    TEST_ASSERT_EQUAL(12, rimSlots(picture, BACKGROUND, 0, SLOTS)); // twelve gaps around the 60 s dial
}

void test_the_120_s_dial_has_twenty_four_gaps() {
    Shot shot;
    startNineBar(shot, 95);
    repaint(shot, picture);
    TEST_ASSERT_EQUAL(24, rimSlots(picture, BACKGROUND, 0, SLOTS));
}

// --- Painting -------------------------------------------------------------------------------------------------------

void test_painting_leaves_the_centre_and_the_corners_alone() {
    Shot shot;
    startNineBar(shot, 28);
    shot.record(20000, reading(9.0f, 2.0f, Controlled::Pressure, 9.0f));
    fill(picture.data(), 999);
    paint(picture.data(), shot, COLOURS, {0, SLOTS});
    int untouched = 0;
    for (int y = 0; y < SIZE; y++) {
        for (int x = 0; x < SIZE; x++) {
            const double radius = std::hypot(x + 0.5 - CENTRE, y + 0.5 - CENTRE);
            const bool dial = radius >= DIAL_INNER && radius < DIAL_OUTER;
            if (!dial)
                untouched++;
            TEST_ASSERT_EQUAL(dial, picture[y * SIZE + x] != 999);
        }
    }
    TEST_ASSERT_GREATER_THAN(SIZE * SIZE / 4, untouched);
    TEST_ASSERT_EQUAL(999, at(picture, 45.0, CENTRE_RADIUS)); // the numbers' disc is inside the dial's inner edge
}

// The property the view rests on: painting only the box of what an operation says changed leaves the same picture
// as painting everything, at every step of a shot that has phase changes, late passes, a rescale and an end.
void test_painting_what_changed_equals_painting_everything() {
    Shot shot;
    ScriptedPuck puck;
    const PlanPhase plan[] = {phase(8, Controlled::Flow, 2.0f), phase(20, Controlled::Pressure, 9.0f),
                              phase(12, Controlled::Pressure, 6.0f)};
    fill(picture.data(), COLOURS.background);
    paint(picture.data(), shot, COLOURS, shot.start(plan, 3));
    size_t current = 0;
    int steps = 0, rescales = 0;
    const auto apply = [&](SlotRange changed) {
        if (changed.from == 0 && changed.to == SLOTS)
            rescales++;
        paint(picture.data(), shot, COLOURS, changed);
        repaint(shot, reference);
        steps++;
        TEST_ASSERT_EQUAL_MEMORY(reference.data(), picture.data(), SIZE * SIZE * sizeof(uint16_t));
    };
    for (uint32_t now = 100; now <= 75000; now += (now % 7000 == 0 ? 700 : 100)) { // a 700 ms stall every 7 s
        const size_t wanted = now < 6000 ? 0 : (now < 31000 ? 1 : 2);              // the first phase ends early, the second late
        if (wanted != current) {
            current = wanted;
            apply(shot.phaseChanged(current, now));
        }
        const SlotRange changed = shot.record(now, puck.step(plan[current].controlled, plan[current].target, now));
        if (!changed.empty())
            apply(changed);
    }
    apply(shot.finish());
    TEST_ASSERT_EQUAL(1, rescales); // at 60 s, and only then
    TEST_ASSERT_EQUAL_UINT32(LONG_PERIOD_MS, shot.periodMs());
    TEST_ASSERT_EQUAL(300, shot.samples());
    TEST_ASSERT_GREATER_THAN(250, steps);
}

// Paints what an operation says changed into `picture`, which must be up to date, and checks it against a full repaint.
void paintChanged(const Shot &shot, SlotRange changed) {
    paint(picture.data(), shot, COLOURS, changed);
    repaint(shot, reference);
    TEST_ASSERT_EQUAL_MEMORY(reference.data(), picture.data(), SIZE * SIZE * sizeof(uint16_t));
}

// The pip at the start of the sample that begins `seconds` into the shot.
uint16_t pipAt(const Shot &shot, double seconds) {
    repaint(shot, picture);
    return at(picture, seconds * 1000.0 * 360.0 / shot.periodMs() + 0.3, 229);
}

void test_a_phase_that_overruns_leaves_no_pip_where_it_was_planned_to_end() {
    Shot shot;
    const PlanPhase plan[] = {phase(10, Controlled::Pressure, 3.0f), phase(20, Controlled::Pressure, 9.0f)};
    shot.start(plan, 2);
    TEST_ASSERT_EQUAL(MID, pipAt(shot, 10.0)); // planned
    shot.record(14000, reading(3.0f, 1.0f, Controlled::Pressure, 3.0f));
    TEST_ASSERT_EQUAL(BACKGROUND, pipAt(shot, 10.0)); // the head passed it and no phase began there
    shot.phaseChanged(1, 14000);
    TEST_ASSERT_EQUAL(MID, pipAt(shot, 14.0)); // began in the sample the head is in
    shot.record(15000, reading(9.0f, 1.0f, Controlled::Pressure, 9.0f));
    TEST_ASSERT_EQUAL(TEXT, pipAt(shot, 0.0));
    TEST_ASSERT_EQUAL(BACKGROUND, pipAt(shot, 10.0));
    TEST_ASSERT_EQUAL(TEXT, pipAt(shot, 14.0));
    shot.finish();
    TEST_ASSERT_EQUAL(BACKGROUND, pipAt(shot, 10.0));
    TEST_ASSERT_EQUAL(TEXT, pipAt(shot, 14.0));
}

void test_a_phase_change_repaints_from_the_head_to_the_plan_s_end_only() {
    Shot shot;
    const PlanPhase plan[] = {phase(8, Controlled::Flow, 2.0f), phase(20, Controlled::Pressure, 9.0f)};
    shot.start(plan, 2);
    shot.record(6000, reading(1.0f, 2.0f, Controlled::Flow, 2.0f));
    const SlotRange changed = shot.phaseChanged(1, 6000); // planned to 28 s, now to 26 s
    TEST_ASSERT_EQUAL(48, changed.from);
    TEST_ASSERT_EQUAL(224, changed.to);
    fill(picture.data(), 999);
    int boxes = 0, area = 0;
    paint(picture.data(), shot, COLOURS, changed, [&](const Box &box) {
        boxes++;
        area += box.width() * box.height();
    });
    TEST_ASSERT_EQUAL(2, boxes); // one for each quadrant the range is in
    TEST_ASSERT_LESS_THAN(2 * 240 * 240, area);
    for (int y = 0; y < SIZE; y++) {
        for (int x = 0; x < SIZE; x++) {
            const int dx2 = 2 * (x - CENTRE) + 1, dy2 = 2 * (y - CENTRE) + 1;
            const int d2 = dx2 * dx2 + dy2 * dy2;
            const bool dial = d2 >= 4 * DIAL_INNER * DIAL_INNER && d2 < 4 * DIAL_OUTER * DIAL_OUTER;
            const int slot = slotOf(dx2, dy2);
            TEST_ASSERT_EQUAL(dial && slot >= 48 && slot < 224, picture[y * SIZE + x] != 999);
        }
    }
}

void test_the_end_repaints_from_the_head_to_the_plan_s_end_only() {
    Shot shot;
    startNineBar(shot, 28);
    shot.record(6000, reading(9.0f, 2.0f, Controlled::Pressure, 9.0f));
    const SlotRange changed = shot.finish();
    TEST_ASSERT_EQUAL(48, changed.from);
    TEST_ASSERT_EQUAL(224, changed.to);
}

void test_a_phase_change_seen_after_the_head_passed_it_paints_its_pip() {
    Shot shot;
    const PlanPhase plan[] = {phase(8, Controlled::Flow, 2.0f), phase(20, Controlled::Pressure, 9.0f)};
    fill(picture.data(), COLOURS.background);
    paintChanged(shot, shot.start(plan, 2));
    paintChanged(shot, shot.record(8000, reading(1.0f, 2.0f, Controlled::Flow, 2.0f)));
    const SlotRange changed = shot.phaseChanged(1, 6000);
    TEST_ASSERT_EQUAL(48, changed.from);
    paintChanged(shot, changed);
    TEST_ASSERT_EQUAL(TEXT, at(picture, 36.3, 229));
}

void test_a_rescale_a_phase_change_and_the_end_in_one_pass() {
    Shot shot;
    const PlanPhase plan[] = {phase(30, Controlled::Pressure, 3.0f), phase(25, Controlled::Pressure, 9.0f)};
    fill(picture.data(), COLOURS.background);
    paintChanged(shot, shot.start(plan, 2));
    paintChanged(shot, shot.record(59900, reading(3.0f, 1.0f, Controlled::Pressure, 3.0f)));
    TEST_ASSERT_EQUAL_UINT32(BASE_PERIOD_MS, shot.periodMs());
    paintChanged(shot, shot.phaseChanged(1, 60200)); // past the 60 s dial's end
    paintChanged(shot, shot.record(60300, reading(9.0f, 1.0f, Controlled::Pressure, 9.0f)));
    TEST_ASSERT_EQUAL_UINT32(LONG_PERIOD_MS, shot.periodMs());
    TEST_ASSERT_EQUAL(PRESSURE_GHOST, at(picture, angleOf(shot, 80.0), 186.5));
    paintChanged(shot, shot.finish());
    TEST_ASSERT_EQUAL(0, count(picture, PRESSURE_GHOST));
    TEST_ASSERT_EQUAL(TEXT, at(picture, 60.0 * 3.0 + 0.3, 229)); // the second phase began in the sample at 60 s
}

void test_a_shot_that_ends_as_it_starts_has_nothing_planned_left() {
    Shot shot;
    const PlanPhase plan[] = {phase(8, Controlled::Flow, 2.0f), phase(20, Controlled::Pressure, 9.0f)};
    fill(picture.data(), COLOURS.background);
    paintChanged(shot, shot.start(plan, 2));
    TEST_ASSERT_GREATER_THAN(0, count(picture, PRESSURE_GHOST));
    paintChanged(shot, shot.finish());
    TEST_ASSERT_EQUAL(0, count(picture, PRESSURE_GHOST));
    TEST_ASSERT_EQUAL(0, count(picture, FLOW_GHOST));
    TEST_ASSERT_EQUAL(0, count(picture, MID));
    TEST_ASSERT_EQUAL(0, count(picture, TEXT));
}

void test_past_the_dial_s_end_the_numbers_still_follow_the_shot() {
    Shot shot;
    shot.start(nullptr, 0);
    shot.record(120000, reading(9.0f, 2.0f));
    TEST_ASSERT_EQUAL(MAX_SAMPLES, shot.samples());
    TEST_ASSERT_TRUE(shot.record(125000, reading(11.0f, 4.0f)).empty()); // nothing more to draw
    TEST_ASSERT_EQUAL(MAX_SAMPLES, shot.samples());
    TEST_ASSERT_EQUAL_FLOAT(11.0f, shot.peakPressure());
    TEST_ASSERT_FLOAT_WITHIN(0.001f, (480 * 2.0f + 20 * 4.0f) / 500.0f, shot.averageFlow());
    TEST_ASSERT_TRUE(shot.phaseChanged(1, 126000).empty());
    TEST_ASSERT_TRUE(shot.finish().empty());
}

// --- Colours and the scripted puck ----------------------------------------------------------------------------------

void test_mixing_gives_the_dark_theme_s_dim_colours() {
    TEST_ASSERT_EQUAL_HEX32(0x19374c, mixRgb(0x2ca4f6, 0x131313, GHOST_MIX_PCT)); // the pressure track
    TEST_ASSERT_EQUAL_HEX32(0x164d37, mixRgb(0x1ffba3, 0x131313, GHOST_MIX_PCT)); // the flow track
    TEST_ASSERT_EQUAL_HEX32(0x626262, mixRgb(0xfafafa, 0x131313, MID_MIX_PCT));
    TEST_ASSERT_EQUAL_HEX32(0x2a2a2a, mixRgb(0xfafafa, 0x131313, FAINT_MIX_PCT));
    TEST_ASSERT_EQUAL_HEX32(0x123456, mixRgb(0x123456, 0xffffff, 100));
    TEST_ASSERT_EQUAL_HEX32(0xffffff, mixRgb(0x123456, 0xffffff, 0));
}

void test_the_scripted_puck_follows_the_target() {
    ScriptedPuck puck;
    Reading last;
    for (uint32_t now = 100; now <= 5000; now += 100)
        last = puck.step(Controlled::Pressure, 9.0f, now);
    TEST_ASSERT_FLOAT_WITHIN(0.05f, 9.0f, last.pressure);
    TEST_ASSERT_FLOAT_WITHIN(0.05f, 1.3f, last.flow); // 4 - 0.3 * 9
    TEST_ASSERT_EQUAL(static_cast<int>(Controlled::Pressure), static_cast<int>(last.controlled));
    TEST_ASSERT_EQUAL_FLOAT(9.0f, last.target);
    for (uint32_t now = 5100; now <= 10000; now += 100)
        last = puck.step(Controlled::Flow, 2.0f, now);
    TEST_ASSERT_FLOAT_WITHIN(0.05f, 2.0f, last.flow);
    TEST_ASSERT_FLOAT_WITHIN(0.05f, 8.0f, last.pressure);
    const Reading same = puck.step(Controlled::Flow, 2.0f, 10000); // no time passed: nothing moves
    TEST_ASSERT_EQUAL_FLOAT(last.pressure, same.pressure);
    puck.reset();
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.0f, puck.step(Controlled::Pressure, 9.0f, 0).pressure);
}

// --- The numbers ----------------------------------------------------------------------------------------------------

void test_numbers_have_one_decimal_place() {
    char text[8];
    formatTenths(9.04f, text);
    TEST_ASSERT_EQUAL_STRING("9.0", text);
    formatTenths(9.05f, text);
    TEST_ASSERT_EQUAL_STRING("9.1", text);
    formatTenths(12.46f, text);
    TEST_ASSERT_EQUAL_STRING("12.5", text);
    formatTenths(0.0f, text);
    TEST_ASSERT_EQUAL_STRING("0.0", text);
    formatTenths(-0.3f, text);
    TEST_ASSERT_EQUAL_STRING("0.0", text);
    formatTenths(NAN, text);
    TEST_ASSERT_EQUAL_STRING("0.0", text);
    formatTenths(1234.5f, text);
    TEST_ASSERT_EQUAL_STRING("99.9", text);
}

void test_the_timer_is_minutes_and_seconds() {
    char text[8];
    formatClock(0, text);
    TEST_ASSERT_EQUAL_STRING("0:00", text);
    formatClock(24900, text);
    TEST_ASSERT_EQUAL_STRING("0:24", text);
    formatClock(65000, text);
    TEST_ASSERT_EQUAL_STRING("1:05", text);
    formatClock(725000, text);
    TEST_ASSERT_EQUAL_STRING("12:05", text);
    formatClock(0xffffffff, text);
    TEST_ASSERT_EQUAL_STRING("99:59", text);
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_the_edge_table_is_the_sine);
    RUN_TEST(test_every_pixel_has_the_slot_of_its_angle);
    RUN_TEST(test_the_axes_are_slot_edges);
    RUN_TEST(test_a_slot_s_box_holds_its_pixels);
    RUN_TEST(test_a_sample_s_box_is_small);
    RUN_TEST(test_boxes_of_nothing_and_of_everything);
    RUN_TEST(test_an_ordinary_shot_ends_at_168_degrees);
    RUN_TEST(test_a_long_profile_starts_on_the_120_s_dial);
    RUN_TEST(test_a_shot_that_overruns_rescales_once);
    RUN_TEST(test_nothing_is_drawn_past_120_s);
    RUN_TEST(test_a_late_pass_fills_the_gap_with_its_reading);
    RUN_TEST(test_a_pass_inside_the_same_sample_draws_nothing);
    RUN_TEST(test_nothing_is_recorded_before_a_start_or_after_the_end);
    RUN_TEST(test_nine_bar_and_two_ml_per_second);
    RUN_TEST(test_values_beyond_the_scale_stop_at_the_ring_s_edge);
    RUN_TEST(test_a_reading_that_is_not_a_number_draws_nothing);
    RUN_TEST(test_on_target_the_fill_covers_the_track);
    RUN_TEST(test_short_of_target_the_track_shows_above_the_fill);
    RUN_TEST(test_a_flow_controlled_phase_has_its_track_in_the_flow_ring);
    RUN_TEST(test_a_simple_profile_has_no_track);
    RUN_TEST(test_the_plan_is_drawn_ahead_of_the_head);
    RUN_TEST(test_a_phase_that_ends_early_moves_the_plan);
    RUN_TEST(test_a_phase_that_runs_long_moves_the_plan_later);
    RUN_TEST(test_a_later_phase_without_a_known_target_has_no_track);
    RUN_TEST(test_phases_past_the_limit_are_left_out);
    RUN_TEST(test_a_finished_shot_shows_only_what_happened);
    RUN_TEST(test_peak_pressure_and_average_flow);
    RUN_TEST(test_thirty_seconds_is_six_o_clock_with_six_gaps);
    RUN_TEST(test_the_120_s_dial_has_twenty_four_gaps);
    RUN_TEST(test_painting_leaves_the_centre_and_the_corners_alone);
    RUN_TEST(test_painting_what_changed_equals_painting_everything);
    RUN_TEST(test_a_phase_that_overruns_leaves_no_pip_where_it_was_planned_to_end);
    RUN_TEST(test_a_phase_change_repaints_from_the_head_to_the_plan_s_end_only);
    RUN_TEST(test_the_end_repaints_from_the_head_to_the_plan_s_end_only);
    RUN_TEST(test_a_phase_change_seen_after_the_head_passed_it_paints_its_pip);
    RUN_TEST(test_a_rescale_a_phase_change_and_the_end_in_one_pass);
    RUN_TEST(test_a_shot_that_ends_as_it_starts_has_nothing_planned_left);
    RUN_TEST(test_past_the_dial_s_end_the_numbers_still_follow_the_shot);
    RUN_TEST(test_mixing_gives_the_dark_theme_s_dim_colours);
    RUN_TEST(test_the_scripted_puck_follows_the_target);
    RUN_TEST(test_numbers_have_one_decimal_place);
    RUN_TEST(test_the_timer_is_minutes_and_seconds);
    return UNITY_END();
}
