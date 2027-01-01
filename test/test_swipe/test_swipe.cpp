// Unit tests: what a drag on the touch screen is, from where the finger landed to where it is.
// Host-side, no ESP32/Arduino runtime — pio test -e native -f test_swipe.

#include <cstdio>
#include <unity.h>

#include "display/core/Swipe.h"

using swipe::AXIS_RATIO;
using swipe::DISTANCE_PX;
using swipe::judge;
using swipe::Verdict;

void setUp() {}
void tearDown() {}

static void assertVerdict(Verdict expected, int dx, int dy) {
    char message[48];
    snprintf(message, sizeof(message), "dx %d, dy %d", dx, dy);
    TEST_ASSERT_TRUE_MESSAGE(expected == judge(dx, dy), message);
}

void test_nothing_is_decided_before_the_distance() {
    assertVerdict(Verdict::Pending, 0, 0);
    assertVerdict(Verdict::Pending, -(DISTANCE_PX - 1), 0);
    assertVerdict(Verdict::Pending, DISTANCE_PX - 1, 0);
    assertVerdict(Verdict::Pending, 0, -(DISTANCE_PX - 1));
    assertVerdict(Verdict::Pending, 0, DISTANCE_PX - 1);
    // Each axis by itself: 59 px both ways is 83 px from the landing point and still not judged.
    assertVerdict(Verdict::Pending, DISTANCE_PX - 1, DISTANCE_PX - 1);
}

void test_the_distance_itself_decides() {
    assertVerdict(Verdict::Left, -DISTANCE_PX, 0);
    assertVerdict(Verdict::Right, DISTANCE_PX, 0);
    assertVerdict(Verdict::Up, 0, -DISTANCE_PX);
    assertVerdict(Verdict::Down, 0, DISTANCE_PX);
}

void test_a_level_drag_is_left_or_right() {
    assertVerdict(Verdict::Left, -70, 0);
    assertVerdict(Verdict::Left, -70, 12);
    assertVerdict(Verdict::Left, -70, -12);
    assertVerdict(Verdict::Right, 120, 20);
}

void test_the_ratio_itself_has_a_direction_and_one_pixel_steeper_has_none() {
    assertVerdict(Verdict::Left, -DISTANCE_PX, DISTANCE_PX / AXIS_RATIO);
    assertVerdict(Verdict::Diagonal, -DISTANCE_PX, DISTANCE_PX / AXIS_RATIO + 1);
    assertVerdict(Verdict::Right, DISTANCE_PX, -DISTANCE_PX / AXIS_RATIO);
    assertVerdict(Verdict::Diagonal, DISTANCE_PX, -(DISTANCE_PX / AXIS_RATIO + 1));
    assertVerdict(Verdict::Up, DISTANCE_PX / AXIS_RATIO, -DISTANCE_PX);
    assertVerdict(Verdict::Diagonal, DISTANCE_PX / AXIS_RATIO + 1, -DISTANCE_PX);
    assertVerdict(Verdict::Down, -DISTANCE_PX / AXIS_RATIO, DISTANCE_PX);
    assertVerdict(Verdict::Diagonal, -(DISTANCE_PX / AXIS_RATIO + 1), DISTANCE_PX);
}

// The spec's diagonal: 70 px left and 50 px down.
void test_a_slanting_drag_is_neither() {
    assertVerdict(Verdict::Diagonal, -70, 50);
    assertVerdict(Verdict::Diagonal, 70, 70);
    assertVerdict(Verdict::Diagonal, -61, -61);
}

// A swipe up for the menu that drifts sideways is not a page swipe: between the two rules no page changes.
void test_a_sloppy_swipe_up_is_no_page_swipe() {
    assertVerdict(Verdict::Up, 20, -80);
    assertVerdict(Verdict::Diagonal, 45, -80);
    assertVerdict(Verdict::Diagonal, 80, -60); // LVGL would call this right; this rule calls it nothing
}

void test_only_left_right_up_and_down_are_directions() {
    TEST_ASSERT_TRUE(swipe::hasDirection(Verdict::Left));
    TEST_ASSERT_TRUE(swipe::hasDirection(Verdict::Right));
    TEST_ASSERT_TRUE(swipe::hasDirection(Verdict::Up));
    TEST_ASSERT_TRUE(swipe::hasDirection(Verdict::Down));
    TEST_ASSERT_FALSE(swipe::hasDirection(Verdict::Pending));
    TEST_ASSERT_FALSE(swipe::hasDirection(Verdict::Diagonal));
}

// --- Where a finger that lifted between two reads is taken to have got to ---

void test_a_moving_finger_is_carried_at_the_speed_of_its_last_step() {
    TEST_ASSERT_EQUAL_INT(-30, swipe::carried(-30, 50, 50)); // the next read found it up: one more step like the last
    TEST_ASSERT_EQUAL_INT(30, swipe::carried(30, 50, 50));
    TEST_ASSERT_EQUAL_INT(-15, swipe::carried(-30, 50, 25)); // found up sooner: less far
}

void test_a_finger_is_carried_one_step_at_most() {
    TEST_ASSERT_EQUAL_INT(-30, swipe::carried(-30, 50, 500));
    TEST_ASSERT_EQUAL_INT(12, swipe::carried(12, 30, 31));
}

void test_a_finger_that_stopped_is_carried_nowhere() {
    TEST_ASSERT_EQUAL_INT(0, swipe::carried(0, 50, 50));
    TEST_ASSERT_EQUAL_INT(0, swipe::carried(-30, 50, 0));
    TEST_ASSERT_EQUAL_INT(0, swipe::carried(-30, 0, 50)); // two samples at one time say nothing of speed
}

void test_the_verdicts_have_names_for_the_log() {
    TEST_ASSERT_EQUAL_STRING("left", swipe::name(Verdict::Left));
    TEST_ASSERT_EQUAL_STRING("right", swipe::name(Verdict::Right));
    TEST_ASSERT_EQUAL_STRING("up", swipe::name(Verdict::Up));
    TEST_ASSERT_EQUAL_STRING("down", swipe::name(Verdict::Down));
    TEST_ASSERT_EQUAL_STRING("diagonal", swipe::name(Verdict::Diagonal));
    TEST_ASSERT_EQUAL_STRING("none", swipe::name(Verdict::Pending));
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_nothing_is_decided_before_the_distance);
    RUN_TEST(test_the_distance_itself_decides);
    RUN_TEST(test_a_level_drag_is_left_or_right);
    RUN_TEST(test_the_ratio_itself_has_a_direction_and_one_pixel_steeper_has_none);
    RUN_TEST(test_a_slanting_drag_is_neither);
    RUN_TEST(test_a_sloppy_swipe_up_is_no_page_swipe);
    RUN_TEST(test_only_left_right_up_and_down_are_directions);
    RUN_TEST(test_a_moving_finger_is_carried_at_the_speed_of_its_last_step);
    RUN_TEST(test_a_finger_is_carried_one_step_at_most);
    RUN_TEST(test_a_finger_that_stopped_is_carried_nowhere);
    RUN_TEST(test_the_verdicts_have_names_for_the_log);
    return UNITY_END();
}
