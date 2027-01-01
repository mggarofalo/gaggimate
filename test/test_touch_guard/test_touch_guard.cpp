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

static void down(Press &press, int x, int y) { press.feed(x, y, true); }
static void up(Press &press, int x, int y) { press.feed(x, y, false); }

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
    TEST_ASSERT_FALSE(press.feed(0, 0, false).lifted); // nothing was down
    Press::Step step = press.feed(240, 372, true);
    TEST_ASSERT_TRUE(step.landed);
    TEST_ASSERT_FALSE(step.lifted);
    step = press.feed(250, 372, true);
    TEST_ASSERT_FALSE(step.landed);
    step = press.feed(260, 372, true); // 20 px from the landing, 10 from the last sample
    TEST_ASSERT_FALSE(step.landed);
    TEST_ASSERT_FALSE(press.isTap());
    step = press.feed(260, 372, false);
    TEST_ASSERT_TRUE(step.lifted);
    TEST_ASSERT_FALSE(press.feed(260, 372, false).lifted);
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
    RUN_TEST(test_a_screen_settles_after_the_settle_time);
    RUN_TEST(test_settling_across_the_millis_wrap);
    return UNITY_END();
}
