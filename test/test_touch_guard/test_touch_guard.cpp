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

void test_a_drag_that_lifts_short_has_no_verdict() {
    Press press;
    downAt(press, 300, 200, 1000);
    downAt(press, 260, 200, 1030);
    press.feed(260, 200, false, 1060, HOLD_MS);
    TEST_ASSERT_TRUE(press.kind() == Press::Kind::Drag);
    TEST_ASSERT_TRUE(press.verdict() == Verdict::Pending);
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
    RUN_TEST(test_a_drag_that_lifts_short_has_no_verdict);
    RUN_TEST(test_the_next_press_has_no_verdict_yet);
    RUN_TEST(test_the_press_reports_what_its_samples_were);
    RUN_TEST(test_a_screen_settles_after_the_settle_time);
    RUN_TEST(test_settling_across_the_millis_wrap);
    return UNITY_END();
}
