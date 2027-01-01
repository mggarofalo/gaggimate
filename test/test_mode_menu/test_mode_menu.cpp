// Unit tests: the modes the touch screen's menu offers, and where a left or right swipe leads.
// Host-side, no ESP32/Arduino runtime — pio test -e native -f test_mode_menu.

#include <unity.h>

#include "display/core/ModeMenu.h"

using mode_menu::afterSwipe;
using mode_menu::Modes;
using mode_menu::offered;

void setUp() {}
void tearDown() {}

static void assertModes(const Modes &modes, const int *expected, int count) {
    TEST_ASSERT_EQUAL_INT(count, modes.count);
    TEST_ASSERT_EQUAL_INT_ARRAY(expected, modes.mode, count);
}

// The four combinations of the menu's two rules: Water is hidden on a dual boiler, Grind without a grinder.
void test_single_boiler_with_grinder_offers_all_four() {
    const int expected[] = {MODE_BREW, MODE_STEAM, MODE_WATER, MODE_GRIND};
    assertModes(offered(false, true), expected, 4);
}

void test_single_boiler_without_grinder_has_no_grind() {
    const int expected[] = {MODE_BREW, MODE_STEAM, MODE_WATER};
    assertModes(offered(false, false), expected, 3);
}

void test_dual_boiler_has_no_water() {
    const int expected[] = {MODE_BREW, MODE_STEAM};
    assertModes(offered(true, false), expected, 2);
}

void test_dual_boiler_with_smart_grind() {
    const int expected[] = {MODE_BREW, MODE_STEAM, MODE_GRIND};
    assertModes(offered(true, true), expected, 3);
}

constexpr int LEFT = 1;   // a swipe left: next
constexpr int RIGHT = -1; // a swipe right: previous

void test_swipe_left_goes_through_the_menus_order_and_wraps() {
    const Modes all = offered(false, true);
    TEST_ASSERT_EQUAL_INT(MODE_STEAM, afterSwipe(all, MODE_BREW, LEFT));
    TEST_ASSERT_EQUAL_INT(MODE_WATER, afterSwipe(all, MODE_STEAM, LEFT));
    TEST_ASSERT_EQUAL_INT(MODE_GRIND, afterSwipe(all, MODE_WATER, LEFT));
    TEST_ASSERT_EQUAL_INT(MODE_BREW, afterSwipe(all, MODE_GRIND, LEFT));
}

void test_swipe_right_goes_back_and_wraps() {
    const Modes all = offered(false, true);
    TEST_ASSERT_EQUAL_INT(MODE_GRIND, afterSwipe(all, MODE_BREW, RIGHT));
    TEST_ASSERT_EQUAL_INT(MODE_WATER, afterSwipe(all, MODE_GRIND, RIGHT));
    TEST_ASSERT_EQUAL_INT(MODE_STEAM, afterSwipe(all, MODE_WATER, RIGHT));
    TEST_ASSERT_EQUAL_INT(MODE_BREW, afterSwipe(all, MODE_STEAM, RIGHT));
}

// The owner's machine with the spare relay set to None: no swipe reaches grind.
void test_without_grinder_no_swipe_reaches_grind() {
    const Modes modes = offered(false, false);
    TEST_ASSERT_EQUAL_INT(MODE_BREW, afterSwipe(modes, MODE_WATER, LEFT));
    TEST_ASSERT_EQUAL_INT(MODE_WATER, afterSwipe(modes, MODE_BREW, RIGHT));
    for (int i = 0; i < modes.count; i++) {
        TEST_ASSERT_NOT_EQUAL(MODE_GRIND, afterSwipe(modes, modes.mode[i], LEFT));
        TEST_ASSERT_NOT_EQUAL(MODE_GRIND, afterSwipe(modes, modes.mode[i], RIGHT));
    }
}

void test_dual_boiler_swipes_between_brew_and_steam() {
    const Modes modes = offered(true, false);
    TEST_ASSERT_EQUAL_INT(MODE_STEAM, afterSwipe(modes, MODE_BREW, LEFT));
    TEST_ASSERT_EQUAL_INT(MODE_BREW, afterSwipe(modes, MODE_STEAM, LEFT));
    TEST_ASSERT_EQUAL_INT(MODE_STEAM, afterSwipe(modes, MODE_BREW, RIGHT));
}

// Left and right are inverses wherever the shown mode is offered.
void test_left_then_right_returns() {
    for (int dual = 0; dual < 2; dual++) {
        for (int grind = 0; grind < 2; grind++) {
            const Modes modes = offered(dual, grind);
            for (int i = 0; i < modes.count; i++) {
                const int shown = modes.mode[i];
                TEST_ASSERT_EQUAL_INT(shown, afterSwipe(modes, afterSwipe(modes, shown, LEFT), RIGHT));
                TEST_ASSERT_EQUAL_INT(shown, afterSwipe(modes, afterSwipe(modes, shown, RIGHT), LEFT));
            }
        }
    }
}

// Grind turned off while its screen is up, or any mode the menu does not hold: both directions lead to brew.
void test_from_a_mode_not_offered_both_directions_lead_to_brew() {
    const Modes modes = offered(false, false);
    TEST_ASSERT_EQUAL_INT(MODE_BREW, afterSwipe(modes, MODE_GRIND, LEFT));
    TEST_ASSERT_EQUAL_INT(MODE_BREW, afterSwipe(modes, MODE_GRIND, RIGHT));
    TEST_ASSERT_EQUAL_INT(MODE_BREW, afterSwipe(offered(true, false), MODE_WATER, LEFT));
    TEST_ASSERT_EQUAL_INT(MODE_BREW, afterSwipe(modes, MODE_STANDBY, RIGHT));
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_single_boiler_with_grinder_offers_all_four);
    RUN_TEST(test_single_boiler_without_grinder_has_no_grind);
    RUN_TEST(test_dual_boiler_has_no_water);
    RUN_TEST(test_dual_boiler_with_smart_grind);
    RUN_TEST(test_swipe_left_goes_through_the_menus_order_and_wraps);
    RUN_TEST(test_swipe_right_goes_back_and_wraps);
    RUN_TEST(test_without_grinder_no_swipe_reaches_grind);
    RUN_TEST(test_dual_boiler_swipes_between_brew_and_steam);
    RUN_TEST(test_left_then_right_returns);
    RUN_TEST(test_from_a_mode_not_offered_both_directions_lead_to_brew);
    return UNITY_END();
}
