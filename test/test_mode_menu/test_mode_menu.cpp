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

// The four combinations of the menu's two rules, as pages from left to right.
void test_single_boiler_with_grinder_offers_all_four() {
    const int expected[] = {MODE_GRIND, MODE_WATER, MODE_BREW, MODE_STEAM};
    assertModes(offered(false, true), expected, 4);
}

void test_single_boiler_without_grinder_has_no_grind() {
    const int expected[] = {MODE_WATER, MODE_BREW, MODE_STEAM};
    assertModes(offered(false, false), expected, 3);
}

void test_dual_boiler_has_no_water() {
    const int expected[] = {MODE_BREW, MODE_STEAM};
    assertModes(offered(true, false), expected, 2);
}

void test_dual_boiler_with_smart_grind() {
    const int expected[] = {MODE_GRIND, MODE_BREW, MODE_STEAM};
    assertModes(offered(true, true), expected, 3);
}

constexpr int LEFT = 1;   // a swipe left: the page to the right
constexpr int RIGHT = -1; // a swipe right: the page to the left

// The owner's machine with the spare relay set to None: water, brew, steam, with brew in the middle.
void test_brew_sits_between_water_and_steam() {
    const Modes modes = offered(false, false);
    TEST_ASSERT_EQUAL_INT(MODE_STEAM, afterSwipe(modes, MODE_BREW, LEFT));
    TEST_ASSERT_EQUAL_INT(MODE_WATER, afterSwipe(modes, MODE_BREW, RIGHT));
    TEST_ASSERT_EQUAL_INT(MODE_BREW, afterSwipe(modes, MODE_STEAM, RIGHT));
    TEST_ASSERT_EQUAL_INT(MODE_BREW, afterSwipe(modes, MODE_WATER, LEFT));
}

void test_a_swipe_at_an_end_stays() {
    const Modes modes = offered(false, false);
    TEST_ASSERT_EQUAL_INT(MODE_STEAM, afterSwipe(modes, MODE_STEAM, LEFT));
    TEST_ASSERT_EQUAL_INT(MODE_WATER, afterSwipe(modes, MODE_WATER, RIGHT));
}

void test_grind_is_the_far_left_page() {
    const Modes modes = offered(false, true);
    TEST_ASSERT_EQUAL_INT(MODE_GRIND, afterSwipe(modes, MODE_WATER, RIGHT));
    TEST_ASSERT_EQUAL_INT(MODE_GRIND, afterSwipe(modes, MODE_GRIND, RIGHT));
    TEST_ASSERT_EQUAL_INT(MODE_WATER, afterSwipe(modes, MODE_GRIND, LEFT));
    // Brew's neighbours are the same with and without a grinder.
    TEST_ASSERT_EQUAL_INT(MODE_STEAM, afterSwipe(modes, MODE_BREW, LEFT));
    TEST_ASSERT_EQUAL_INT(MODE_WATER, afterSwipe(modes, MODE_BREW, RIGHT));
}

void test_without_grinder_no_swipe_reaches_grind() {
    const Modes modes = offered(false, false);
    for (int i = 0; i < modes.count; i++) {
        TEST_ASSERT_NOT_EQUAL(MODE_GRIND, afterSwipe(modes, modes.mode[i], LEFT));
        TEST_ASSERT_NOT_EQUAL(MODE_GRIND, afterSwipe(modes, modes.mode[i], RIGHT));
    }
}

void test_dual_boiler_swipes_between_brew_and_steam() {
    const Modes modes = offered(true, false);
    TEST_ASSERT_EQUAL_INT(MODE_STEAM, afterSwipe(modes, MODE_BREW, LEFT));
    TEST_ASSERT_EQUAL_INT(MODE_BREW, afterSwipe(modes, MODE_STEAM, RIGHT));
    TEST_ASSERT_EQUAL_INT(MODE_BREW, afterSwipe(modes, MODE_BREW, RIGHT));
    TEST_ASSERT_EQUAL_INT(MODE_STEAM, afterSwipe(modes, MODE_STEAM, LEFT));
}

// Away from the ends, left and right are inverses; at an end the swipe stays, so the pair comes back one page short.
void test_left_then_right_returns_away_from_the_ends() {
    for (int dual = 0; dual < 2; dual++) {
        for (int grind = 0; grind < 2; grind++) {
            const Modes modes = offered(dual, grind);
            for (int i = 0; i + 1 < modes.count; i++)
                TEST_ASSERT_EQUAL_INT(modes.mode[i], afterSwipe(modes, afterSwipe(modes, modes.mode[i], LEFT), RIGHT));
            for (int i = 1; i < modes.count; i++)
                TEST_ASSERT_EQUAL_INT(modes.mode[i], afterSwipe(modes, afterSwipe(modes, modes.mode[i], RIGHT), LEFT));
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

// Opening the menu: quiet from an idle page, as upstream while something runs or from the shot or standby screen.
// --- What a swipe does, and why not ---

static void assertOutcome(mode_menu::SwipeEffect effect, int mode, mode_menu::SwipeOutcome actual) {
    TEST_ASSERT_TRUE(effect == actual.effect);
    TEST_ASSERT_EQUAL_INT(mode, actual.mode);
}

void test_a_swipe_moves_to_the_neighbouring_page() {
    const auto modes = offered(false, false);
    assertOutcome(mode_menu::SwipeEffect::Moved, MODE_STEAM, mode_menu::swipeOutcome(modes, MODE_BREW, false, false, LEFT));
    assertOutcome(mode_menu::SwipeEffect::Moved, MODE_WATER, mode_menu::swipeOutcome(modes, MODE_BREW, false, false, RIGHT));
}

void test_a_swipe_at_an_end_says_so() {
    const auto modes = offered(false, false);
    assertOutcome(mode_menu::SwipeEffect::AtEnd, MODE_STEAM, mode_menu::swipeOutcome(modes, MODE_STEAM, false, false, LEFT));
    assertOutcome(mode_menu::SwipeEffect::AtEnd, MODE_WATER, mode_menu::swipeOutcome(modes, MODE_WATER, false, false, RIGHT));
}

void test_a_swipe_off_the_mode_pages_is_not_one() {
    assertOutcome(mode_menu::SwipeEffect::NotModePage, MODE_STANDBY,
                  mode_menu::swipeOutcome(offered(false, true), MODE_STANDBY, false, false, LEFT));
    // Whatever else is true: the status screen during a shot is not a mode page first.
    assertOutcome(mode_menu::SwipeEffect::NotModePage, MODE_STANDBY,
                  mode_menu::swipeOutcome(offered(false, true), MODE_STANDBY, true, true, RIGHT));
}

void test_a_swipe_does_not_interrupt_what_runs_or_a_question() {
    const auto modes = offered(false, false);
    assertOutcome(mode_menu::SwipeEffect::Active, MODE_WATER, mode_menu::swipeOutcome(modes, MODE_WATER, true, false, LEFT));
    assertOutcome(mode_menu::SwipeEffect::Asking, MODE_BREW, mode_menu::swipeOutcome(modes, MODE_BREW, false, true, LEFT));
    assertOutcome(mode_menu::SwipeEffect::Active, MODE_BREW, mode_menu::swipeOutcome(modes, MODE_BREW, true, true, RIGHT));
    // Also at an end, where it would do nothing anyway: the reason given is the one that holds wherever the page is.
    assertOutcome(mode_menu::SwipeEffect::Active, MODE_STEAM, mode_menu::swipeOutcome(modes, MODE_STEAM, true, false, LEFT));
}

void test_a_swipe_from_a_page_no_longer_offered_moves_to_brew() {
    assertOutcome(mode_menu::SwipeEffect::Moved, MODE_BREW,
                  mode_menu::swipeOutcome(offered(false, false), MODE_GRIND, false, false, LEFT));
}

void test_opening_the_menu_from_an_idle_page_keeps_the_mode() { TEST_ASSERT_FALSE(mode_menu::menuOpenResets(false, false)); }

void test_opening_the_menu_stops_what_runs() {
    TEST_ASSERT_TRUE(mode_menu::menuOpenResets(false, true));
    TEST_ASSERT_TRUE(mode_menu::menuOpenResets(true, true));
}

void test_opening_the_menu_from_the_shot_or_standby_screen_is_as_upstream() {
    TEST_ASSERT_TRUE(mode_menu::menuOpenResets(true, false));
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_single_boiler_with_grinder_offers_all_four);
    RUN_TEST(test_single_boiler_without_grinder_has_no_grind);
    RUN_TEST(test_dual_boiler_has_no_water);
    RUN_TEST(test_dual_boiler_with_smart_grind);
    RUN_TEST(test_brew_sits_between_water_and_steam);
    RUN_TEST(test_a_swipe_at_an_end_stays);
    RUN_TEST(test_grind_is_the_far_left_page);
    RUN_TEST(test_without_grinder_no_swipe_reaches_grind);
    RUN_TEST(test_dual_boiler_swipes_between_brew_and_steam);
    RUN_TEST(test_left_then_right_returns_away_from_the_ends);
    RUN_TEST(test_from_a_mode_not_offered_both_directions_lead_to_brew);
    RUN_TEST(test_a_swipe_moves_to_the_neighbouring_page);
    RUN_TEST(test_a_swipe_at_an_end_says_so);
    RUN_TEST(test_a_swipe_off_the_mode_pages_is_not_one);
    RUN_TEST(test_a_swipe_does_not_interrupt_what_runs_or_a_question);
    RUN_TEST(test_a_swipe_from_a_page_no_longer_offered_moves_to_brew);
    RUN_TEST(test_opening_the_menu_from_an_idle_page_keeps_the_mode);
    RUN_TEST(test_opening_the_menu_stops_what_runs);
    RUN_TEST(test_opening_the_menu_from_the_shot_or_standby_screen_is_as_upstream);
    return UNITY_END();
}
