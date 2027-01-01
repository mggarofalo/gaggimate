// Unit tests: which touches count as taps, and when a newly shown screen's commanding controls take them.
// Host-side, no ESP32/Arduino runtime — pio test -e native -f test_touch_guard.

#include <unity.h>

#include "display/core/TouchGuard.h"

using touch_guard::Press;
using touch_guard::SETTLE_MS;
using touch_guard::settled;
using touch_guard::TRAVEL_LIMIT_PX;

void setUp() {}
void tearDown() {}

constexpr unsigned long HOLD_MS = 400; // LVGL's default long-press time, which the glue passes in from the driver

// Samples 30 ms apart from 1000 on, unless a test gives the time.
static unsigned long clockMs = 1000;
static void down(Press &press, int x, int y) { press.feed(x, y, true, clockMs += 30, HOLD_MS); }
static void up(Press &press, int x, int y) { press.feed(x, y, false, clockMs += 30, HOLD_MS); }
static void downAt(Press &press, int x, int y, unsigned long now) { press.feed(x, y, true, now, HOLD_MS); }

void test_a_press_that_does_not_move_is_a_tap() {
    Press press;
    down(press, 240, 372);
    TEST_ASSERT_TRUE(press.isTap());
    down(press, 240, 372);
    TEST_ASSERT_TRUE(press.isTap());
}

void test_a_little_movement_is_still_a_tap() {
    Press press;
    down(press, 240, 372);
    down(press, 246, 377); // 8 px
    TEST_ASSERT_TRUE(press.isTap());
}

void test_the_limit_itself_is_a_tap_and_one_pixel_more_is_not() {
    Press press;
    down(press, 100, 100);
    down(press, 100 + TRAVEL_LIMIT_PX, 100);
    TEST_ASSERT_TRUE(press.isTap());
    down(press, 100 + TRAVEL_LIMIT_PX + 1, 100);
    TEST_ASSERT_FALSE(press.isTap());
}

void test_travel_is_measured_in_every_direction() {
    const int steps[][2] = {{-30, 0}, {30, 0}, {0, -30}, {0, 30}, {11, 11}, {-11, -11}};
    for (const auto &step : steps) {
        Press press;
        down(press, 240, 240);
        down(press, 240 + step[0], 240 + step[1]);
        TEST_ASSERT_FALSE(press.isTap());
    }
    Press diagonal;
    down(diagonal, 240, 240);
    down(diagonal, 249, 249); // 12.7 px
    TEST_ASSERT_TRUE(diagonal.isTap());
}

// Slide off a control and back onto it: the finger lifts where it landed, and it is still not a tap.
void test_there_and_back_is_not_a_tap() {
    Press press;
    down(press, 240, 372);
    down(press, 280, 372);
    down(press, 240, 372);
    TEST_ASSERT_FALSE(press.isTap());
}

// The finger lands on the first pressed sample after a released one, and nowhere else: travel is from there however
// many samples follow.
void test_the_press_lands_once_and_lifts_once() {
    Press press;
    TEST_ASSERT_FALSE(press.feed(0, 0, false, 0, HOLD_MS).lifted); // nothing was down
    Press::Step step = press.feed(240, 372, true, 30, HOLD_MS);
    TEST_ASSERT_TRUE(step.landed);
    TEST_ASSERT_FALSE(step.lifted);
    step = press.feed(250, 372, true, 60, HOLD_MS);
    TEST_ASSERT_FALSE(step.landed);
    step = press.feed(260, 372, true, 90, HOLD_MS); // 20 px from the landing, 10 from the last sample
    TEST_ASSERT_FALSE(step.landed);
    TEST_ASSERT_FALSE(press.isTap());
    step = press.feed(260, 372, false, 120, HOLD_MS);
    TEST_ASSERT_TRUE(step.lifted);
    TEST_ASSERT_FALSE(press.feed(260, 372, false, 150, HOLD_MS).lifted);
}

// What the press was is still known when LVGL processes the lift, and until the next press lands.
void test_the_verdict_outlives_the_lift() {
    Press press;
    down(press, 240, 372);
    down(press, 300, 372);
    up(press, 300, 372);
    TEST_ASSERT_FALSE(press.isTap());
}

// The panel's driver leaves the point alone on a released sample, and the simulator's gives the mouse's: neither
// counts as travel.
void test_the_point_of_a_released_sample_is_not_travel() {
    Press press;
    down(press, 240, 372);
    up(press, 400, 100);
    TEST_ASSERT_TRUE(press.isTap());
}

void test_the_next_press_starts_afresh() {
    Press press;
    down(press, 240, 372);
    down(press, 400, 372);
    TEST_ASSERT_FALSE(press.isTap());
    up(press, 400, 372);
    down(press, 400, 100);
    TEST_ASSERT_TRUE(press.isTap());
    down(press, 404, 100);
    TEST_ASSERT_TRUE(press.isTap());
}

// --- Tap, hold or drag ---

void test_a_press_starts_as_a_tap() {
    Press press;
    downAt(press, 240, 372, 5000);
    downAt(press, 243, 372, 5000 + HOLD_MS); // the long-press time itself has not passed it
    TEST_ASSERT_TRUE(press.kind() == Press::Kind::Tap);
}

void test_leaving_the_circle_before_the_long_press_time_is_a_drag() {
    Press press;
    downAt(press, 240, 372, 5000);
    downAt(press, 240 - TRAVEL_LIMIT_PX - 1, 372, 5000 + HOLD_MS - 10);
    TEST_ASSERT_TRUE(press.kind() == Press::Kind::Drag);
    downAt(press, 100, 372, 9000); // however long it then lasts
    TEST_ASSERT_TRUE(press.kind() == Press::Kind::Drag);
}

void test_staying_in_the_circle_past_the_long_press_time_is_a_hold() {
    Press press;
    downAt(press, 240, 372, 5000);
    downAt(press, 246, 372, 5000 + HOLD_MS + 1);
    TEST_ASSERT_TRUE(press.kind() == Press::Kind::Hold);
    TEST_ASSERT_TRUE(press.isTap()); // lifting now clicks, as a long press always has
}

// A hold that then slides away stays a hold: it never becomes a drag, and it no longer clicks.
void test_a_hold_that_slides_away_is_not_a_drag() {
    Press press;
    downAt(press, 240, 372, 5000);
    downAt(press, 240, 372, 5000 + HOLD_MS + 1);
    downAt(press, 120, 372, 5000 + HOLD_MS + 300);
    TEST_ASSERT_TRUE(press.kind() == Press::Kind::Hold);
    TEST_ASSERT_FALSE(press.isTap());
}

// The sample that first finds the finger outside the circle is also the first after the long-press time: what was
// seen, the movement, counts.
void test_movement_seen_on_a_late_sample_is_a_drag() {
    Press press;
    downAt(press, 240, 372, 5000);
    downAt(press, 242, 372, 5000 + HOLD_MS - 20);
    downAt(press, 200, 372, 5000 + HOLD_MS + 10);
    TEST_ASSERT_TRUE(press.kind() == Press::Kind::Drag);
}

void test_the_long_press_time_is_counted_across_the_clock_wrap() {
    const unsigned long landedAt = 0UL - 100; // 100 ms before the clock wraps
    Press press;
    downAt(press, 240, 372, landedAt);
    downAt(press, 240, 372, HOLD_MS - 100); // 400 ms on: not yet
    TEST_ASSERT_TRUE(press.kind() == Press::Kind::Tap);
    downAt(press, 240, 372, HOLD_MS - 99);
    TEST_ASSERT_TRUE(press.kind() == Press::Kind::Hold);
}

void test_the_next_press_is_a_tap_again() {
    Press press;
    down(press, 240, 372);
    down(press, 300, 372);
    TEST_ASSERT_TRUE(press.kind() == Press::Kind::Drag);
    up(press, 300, 372);
    TEST_ASSERT_TRUE(press.kind() == Press::Kind::Drag); // what the last press was is still known
    down(press, 100, 100);
    TEST_ASSERT_TRUE(press.kind() == Press::Kind::Tap);
}

// --- The drag's verdict ---

using swipe::Verdict;

// A drag left at 20 px a sample: pending until it is 60 px out, decided on that sample and on no other.
void test_a_drag_is_judged_once_when_it_is_far_enough() {
    Press press;
    TEST_ASSERT_FALSE(press.feed(300, 200, true, 1000, HOLD_MS).decided);
    TEST_ASSERT_FALSE(press.feed(280, 200, true, 1030, HOLD_MS).decided);
    TEST_ASSERT_FALSE(press.feed(260, 201, true, 1060, HOLD_MS).decided);
    TEST_ASSERT_TRUE(press.verdict() == Verdict::Pending);
    TEST_ASSERT_TRUE(press.feed(240, 202, true, 1090, HOLD_MS).decided);
    TEST_ASSERT_TRUE(press.verdict() == Verdict::Left);
    TEST_ASSERT_FALSE(press.feed(220, 202, true, 1120, HOLD_MS).decided);
    TEST_ASSERT_FALSE(press.feed(220, 202, false, 1150, HOLD_MS).decided);
    TEST_ASSERT_TRUE(press.verdict() == Verdict::Left);
}

// Where the drag goes after its verdict does not change it: left, then far down, is still left.
void test_the_first_verdict_stands() {
    Press press;
    downAt(press, 300, 200, 1000);
    downAt(press, 230, 200, 1030);
    TEST_ASSERT_TRUE(press.verdict() == Verdict::Left);
    downAt(press, 230, 400, 1060);
    downAt(press, 400, 400, 1090);
    TEST_ASSERT_TRUE(press.verdict() == Verdict::Left);
}

// However slowly, and with a rest on the way: 2 px a sample for 20 samples, a second's rest, then on.
void test_speed_and_pauses_do_not_matter() {
    Press press;
    unsigned long now = 1000;
    int x = 300;
    downAt(press, x, 200, now);
    for (int i = 0; i < 20; i++)
        downAt(press, x -= 2, 200, now += 30);
    TEST_ASSERT_TRUE(press.kind() == Press::Kind::Drag);
    TEST_ASSERT_TRUE(press.verdict() == Verdict::Pending);
    for (int i = 0; i < 33; i++)
        downAt(press, x, 200, now += 30);
    TEST_ASSERT_TRUE(press.verdict() == Verdict::Pending);
    for (int i = 0; i < 10; i++)
        downAt(press, x -= 2, 200, now += 30);
    TEST_ASSERT_TRUE(press.verdict() == Verdict::Left);
}

// Hold start until the flush caution opens, then slide away: that is not also a swipe.
void test_a_hold_is_never_a_swipe() {
    Press press;
    downAt(press, 240, 372, 1000);
    downAt(press, 240, 372, 1000 + HOLD_MS + 1);
    Press::Step step = press.feed(100, 372, true, 1000 + HOLD_MS + 200, HOLD_MS);
    TEST_ASSERT_FALSE(step.decided);
    TEST_ASSERT_TRUE(press.verdict() == Verdict::Pending);
}

// 40 px, a stop, and the lift: the finger is carried nowhere, and the drag is short.
void test_a_drag_that_stops_short_has_no_verdict() {
    Press press;
    downAt(press, 300, 200, 1000);
    downAt(press, 260, 200, 1030);
    downAt(press, 260, 200, 1060);
    TEST_ASSERT_FALSE(press.feed(260, 200, false, 1090, HOLD_MS).decided);
    TEST_ASSERT_TRUE(press.kind() == Press::Kind::Drag);
    TEST_ASSERT_TRUE(press.verdict() == Verdict::Pending);
    TEST_ASSERT_FALSE(press.judgedAtLift());
}

// --- A slanting drag ---

// The thumb arcs: 62 px left and 33 up is neither, and it is judged again until it has run level far enough.
void test_a_slanting_drag_is_judged_until_it_has_a_direction() {
    Press press;
    downAt(press, 300, 200, 1000);
    TEST_ASSERT_FALSE(press.feed(238, 167, true, 1050, HOLD_MS).decided);
    TEST_ASSERT_TRUE(press.verdict() == Verdict::Diagonal);
    TEST_ASSERT_FALSE(press.feed(230, 163, true, 1100, HOLD_MS).decided); // 70 left, 37 up: still under 2 to 1
    TEST_ASSERT_TRUE(press.verdict() == Verdict::Diagonal);
    TEST_ASSERT_TRUE(press.feed(150, 160, true, 1150, HOLD_MS).decided); // 150 left, 40 up
    TEST_ASSERT_TRUE(press.verdict() == Verdict::Left);
    TEST_ASSERT_FALSE(press.judgedAtLift());
    TEST_ASSERT_FALSE(press.feed(120, 160, true, 1200, HOLD_MS).decided);
}

// 70 px left and 50 px down, a stop, and the lift: no direction, and none is made up at the lift.
void test_a_drag_that_stays_slanting_has_no_direction() {
    Press press;
    downAt(press, 300, 200, 1000);
    downAt(press, 230, 250, 1050);
    downAt(press, 230, 250, 1100);
    TEST_ASSERT_FALSE(press.feed(230, 250, false, 1150, HOLD_MS).decided);
    TEST_ASSERT_TRUE(press.verdict() == Verdict::Diagonal);
}

// A slanting drag that comes back inside 60 px is pending again, not diagonal for good.
void test_a_slanting_drag_that_comes_back_is_pending_again() {
    Press press;
    downAt(press, 300, 200, 1000);
    downAt(press, 235, 160, 1050);
    TEST_ASSERT_TRUE(press.verdict() == Verdict::Diagonal);
    downAt(press, 270, 190, 1100);
    TEST_ASSERT_TRUE(press.verdict() == Verdict::Pending);
}

// --- A drag that lifts while it moves ---

// A flick: seen 45 px out, and gone by the next read. It was heading a step further, which is far enough.
void test_a_flick_is_judged_where_it_was_heading() {
    Press press;
    downAt(press, 300, 200, 1000);
    TEST_ASSERT_FALSE(press.feed(255, 201, true, 1045, HOLD_MS).decided);
    const Press::Step step = press.feed(255, 201, false, 1090, HOLD_MS);
    TEST_ASSERT_TRUE(step.lifted);
    TEST_ASSERT_TRUE(step.decided);
    TEST_ASSERT_TRUE(press.verdict() == Verdict::Left);
    TEST_ASSERT_TRUE(press.judgedAtLift());
    TEST_ASSERT_EQUAL_INT(-45, press.dx()); // what was seen is still what is reported
}

// A tap that slipped: 20 px in all, 10 px a read. One more step is 30 px, and no swipe.
void test_a_slipped_tap_is_not_carried_into_a_swipe() {
    Press press;
    downAt(press, 300, 200, 1000);
    downAt(press, 290, 200, 1050);
    downAt(press, 280, 200, 1100);
    TEST_ASSERT_FALSE(press.feed(280, 200, false, 1150, HOLD_MS).decided);
    TEST_ASSERT_TRUE(press.kind() == Press::Kind::Drag);
    TEST_ASSERT_TRUE(press.verdict() == Verdict::Pending);
}

// The read that finds the finger up comes half a second late: the finger is carried one step, not ten. 20 px seen
// at 10 px a read: at that speed for half a second it would be 120 px out; one step further is 30.
void test_a_late_read_carries_the_finger_one_step_at_most() {
    Press press;
    downAt(press, 300, 200, 1000);
    downAt(press, 290, 200, 1050);
    downAt(press, 280, 200, 1100);
    TEST_ASSERT_FALSE(press.feed(280, 200, false, 1600, HOLD_MS).decided);
    TEST_ASSERT_TRUE(press.verdict() == Verdict::Pending);
}

// A hold that slides away and lifts while it moves is still a hold.
void test_a_hold_is_not_judged_at_the_lift() {
    Press press;
    downAt(press, 240, 372, 1000);
    downAt(press, 240, 372, 1000 + HOLD_MS + 1);
    downAt(press, 180, 372, 1000 + HOLD_MS + 50);
    TEST_ASSERT_FALSE(press.feed(180, 372, false, 1000 + HOLD_MS + 100, HOLD_MS).decided);
    TEST_ASSERT_TRUE(press.verdict() == Verdict::Pending);
}

// --- What the log line needs to show a judgement at the lift ---

void test_the_last_step_is_from_the_sample_before_the_last() {
    Press press;
    downAt(press, 300, 200, 1000);
    TEST_ASSERT_EQUAL_INT(0, press.lastStepDx()); // a landing has no step yet
    TEST_ASSERT_EQUAL_UINT32(0, press.lastStepMs());
    downAt(press, 280, 203, 1040);
    downAt(press, 255, 201, 1085);
    TEST_ASSERT_EQUAL_INT(-25, press.lastStepDx());
    TEST_ASSERT_EQUAL_INT(-2, press.lastStepDy());
    TEST_ASSERT_EQUAL_UINT32(45, press.lastStepMs());
    press.feed(255, 201, false, 1130, HOLD_MS);
    TEST_ASSERT_EQUAL_INT(-25, press.lastStepDx()); // the lift is no step
}

void test_the_time_to_the_lift_is_from_the_last_sample() {
    Press press;
    downAt(press, 300, 200, 1000);
    downAt(press, 255, 200, 1045);
    TEST_ASSERT_TRUE(press.isDown());
    TEST_ASSERT_EQUAL_UINT32(0, press.liftedAfterMs());
    press.feed(255, 200, false, 1097, HOLD_MS);
    TEST_ASSERT_FALSE(press.isDown());
    TEST_ASSERT_EQUAL_UINT32(52, press.liftedAfterMs());
    press.feed(255, 200, false, 1150, HOLD_MS); // a second released sample is no lift
    TEST_ASSERT_EQUAL_UINT32(52, press.liftedAfterMs());
}

// A press 45 ms after a lift is one stroke in two parts: the driver lost the finger for a read.
void test_a_press_knows_how_long_after_the_last_lift_it_landed() {
    Press press;
    downAt(press, 300, 200, 1000);
    TEST_ASSERT_FALSE(press.followsALift()); // the first press follows none
    downAt(press, 260, 200, 1045);
    press.feed(260, 200, false, 1090, HOLD_MS);
    downAt(press, 230, 200, 1135);
    TEST_ASSERT_TRUE(press.followsALift());
    TEST_ASSERT_EQUAL_UINT32(45, press.sinceLastLiftMs());
    TEST_ASSERT_TRUE(press.isDown());
    TEST_ASSERT_EQUAL_UINT32(0, press.liftedAfterMs());
    downAt(press, 200, 200, 1180);
    TEST_ASSERT_EQUAL_UINT32(45, press.sinceLastLiftMs()); // of the landing, whatever follows
}

void test_the_next_press_has_no_verdict_yet() {
    Press press;
    downAt(press, 300, 200, 1000);
    downAt(press, 200, 200, 1030);
    press.feed(200, 200, false, 1060, HOLD_MS);
    TEST_ASSERT_TRUE(press.verdict() == Verdict::Left);
    downAt(press, 100, 100, 2000);
    TEST_ASSERT_TRUE(press.verdict() == Verdict::Pending);
}

// What the log line says of a press: from the landing point to the last point on the glass.
void test_the_press_reports_what_its_samples_were() {
    Press press;
    downAt(press, 300, 200, 1000);
    downAt(press, 280, 203, 1030);
    downAt(press, 230, 196, 1150); // a read that came late
    downAt(press, 228, 196, 1180);
    press.feed(0, 0, false, 1210, HOLD_MS);
    TEST_ASSERT_EQUAL_INT(-72, press.dx());
    TEST_ASSERT_EQUAL_INT(-4, press.dy());
    TEST_ASSERT_EQUAL_UINT32(180, press.durationMs());
    TEST_ASSERT_EQUAL_INT(4, press.samples());
    TEST_ASSERT_EQUAL_UINT32(120, press.longestGapMs());
    downAt(press, 10, 10, 5000); // the gap since the last press is not a gap in this one
    TEST_ASSERT_EQUAL_INT(1, press.samples());
    TEST_ASSERT_EQUAL_UINT32(0, press.longestGapMs());
    TEST_ASSERT_EQUAL_UINT32(0, press.durationMs());
}

void test_a_screen_settles_after_the_settle_time() {
    TEST_ASSERT_FALSE(settled(1000, 1000));
    TEST_ASSERT_FALSE(settled(1000 + SETTLE_MS - 1, 1000));
    TEST_ASSERT_TRUE(settled(1000 + SETTLE_MS, 1000));
    TEST_ASSERT_TRUE(settled(3600000, 1000));
}

void test_settling_across_the_millis_wrap() {
    const unsigned long shownAt = 0UL - 300; // 300 ms before millis() wraps
    TEST_ASSERT_FALSE(settled(shownAt + 100, shownAt));
    TEST_ASSERT_FALSE(settled(SETTLE_MS - 301, shownAt)); // after the wrap, 699 ms on
    TEST_ASSERT_TRUE(settled(SETTLE_MS - 300, shownAt));
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_a_press_that_does_not_move_is_a_tap);
    RUN_TEST(test_a_little_movement_is_still_a_tap);
    RUN_TEST(test_the_limit_itself_is_a_tap_and_one_pixel_more_is_not);
    RUN_TEST(test_travel_is_measured_in_every_direction);
    RUN_TEST(test_there_and_back_is_not_a_tap);
    RUN_TEST(test_the_press_lands_once_and_lifts_once);
    RUN_TEST(test_the_verdict_outlives_the_lift);
    RUN_TEST(test_the_point_of_a_released_sample_is_not_travel);
    RUN_TEST(test_the_next_press_starts_afresh);
    RUN_TEST(test_a_press_starts_as_a_tap);
    RUN_TEST(test_leaving_the_circle_before_the_long_press_time_is_a_drag);
    RUN_TEST(test_staying_in_the_circle_past_the_long_press_time_is_a_hold);
    RUN_TEST(test_a_hold_that_slides_away_is_not_a_drag);
    RUN_TEST(test_movement_seen_on_a_late_sample_is_a_drag);
    RUN_TEST(test_the_long_press_time_is_counted_across_the_clock_wrap);
    RUN_TEST(test_the_next_press_is_a_tap_again);
    RUN_TEST(test_a_drag_is_judged_once_when_it_is_far_enough);
    RUN_TEST(test_the_first_verdict_stands);
    RUN_TEST(test_speed_and_pauses_do_not_matter);
    RUN_TEST(test_a_hold_is_never_a_swipe);
    RUN_TEST(test_a_drag_that_stops_short_has_no_verdict);
    RUN_TEST(test_a_slanting_drag_is_judged_until_it_has_a_direction);
    RUN_TEST(test_a_drag_that_stays_slanting_has_no_direction);
    RUN_TEST(test_a_slanting_drag_that_comes_back_is_pending_again);
    RUN_TEST(test_a_flick_is_judged_where_it_was_heading);
    RUN_TEST(test_a_slipped_tap_is_not_carried_into_a_swipe);
    RUN_TEST(test_a_late_read_carries_the_finger_one_step_at_most);
    RUN_TEST(test_a_hold_is_not_judged_at_the_lift);
    RUN_TEST(test_the_last_step_is_from_the_sample_before_the_last);
    RUN_TEST(test_the_time_to_the_lift_is_from_the_last_sample);
    RUN_TEST(test_a_press_knows_how_long_after_the_last_lift_it_landed);
    RUN_TEST(test_the_next_press_has_no_verdict_yet);
    RUN_TEST(test_the_press_reports_what_its_samples_were);
    RUN_TEST(test_a_screen_settles_after_the_settle_time);
    RUN_TEST(test_settling_across_the_millis_wrap);
    return UNITY_END();
}
