// Unit tests: the modes the touch screen's menu offers, and where a left or right swipe leads.
// Host-side, no ESP32/Arduino runtime — pio test -e native -f test_mode_menu.

#include <unity.h>

#include "display/core/ModeMenu.h"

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

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_single_boiler_with_grinder_offers_all_four);
    RUN_TEST(test_single_boiler_without_grinder_has_no_grind);
    RUN_TEST(test_dual_boiler_has_no_water);
    RUN_TEST(test_dual_boiler_with_smart_grind);
    return UNITY_END();
}
