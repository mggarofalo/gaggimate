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

void test_a_press_that_does_not_move_is_a_tap() {
    Press press;
    press.land(240, 372);
    TEST_ASSERT_TRUE(press.isTap());
    press.moveTo(240, 372);
    TEST_ASSERT_TRUE(press.isTap());
}

void test_a_little_movement_is_still_a_tap() {
    Press press;
    press.land(240, 372);
    press.moveTo(246, 377); // 8 px
    TEST_ASSERT_TRUE(press.isTap());
}

void test_the_limit_itself_is_a_tap_and_one_pixel_more_is_not() {
    Press press;
    press.land(100, 100);
    press.moveTo(100 + TRAVEL_LIMIT_PX, 100);
    TEST_ASSERT_TRUE(press.isTap());
    press.moveTo(100 + TRAVEL_LIMIT_PX + 1, 100);
    TEST_ASSERT_FALSE(press.isTap());
}

void test_travel_is_measured_in_every_direction() {
    const int steps[][2] = {{-30, 0}, {30, 0}, {0, -30}, {0, 30}, {11, 11}, {-11, -11}};
    for (const auto &step : steps) {
        Press press;
        press.land(240, 240);
        press.moveTo(240 + step[0], 240 + step[1]);
        TEST_ASSERT_FALSE(press.isTap());
    }
    Press diagonal;
    diagonal.land(240, 240);
    diagonal.moveTo(249, 249); // 12.7 px
    TEST_ASSERT_TRUE(diagonal.isTap());
}

// Slide off a control and back onto it: the finger lifts where it landed, and it is still not a tap.
void test_there_and_back_is_not_a_tap() {
    Press press;
    press.land(240, 372);
    press.moveTo(280, 372);
    press.moveTo(240, 372);
    TEST_ASSERT_FALSE(press.isTap());
}

void test_the_next_press_starts_afresh() {
    Press press;
    press.land(240, 372);
    press.moveTo(400, 372);
    TEST_ASSERT_FALSE(press.isTap());
    press.land(400, 100);
    TEST_ASSERT_TRUE(press.isTap());
    press.moveTo(404, 100);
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
    RUN_TEST(test_the_next_press_starts_afresh);
    RUN_TEST(test_a_screen_settles_after_the_settle_time);
    RUN_TEST(test_settling_across_the_millis_wrap);
    return UNITY_END();
}
