// Unit tests: the side buttons and page icons on the mode pages: which is shown and live when, and what the generated
// widgets are told. Where they sit is checked by scripts/eez/fork_edits.py.
// Host-side, no ESP32/Arduino runtime — pio test -e native -f test_home_controls.

#include <initializer_list>
#include <unity.h>

#include "display/ui/default/HomeControlsModel.h"

using namespace home_controls;

void setUp() {}
void tearDown() {}

static const Control ALL[] = {Control::Profile, Control::Adjust, Control::Standby, Control::Flush};

static State idle(int page) { return State{page, false, false, false, false}; }

// --- Which is live when ---

void test_standby_is_on_every_mode_page() {
    for (int page : {MODE_BREW, MODE_STEAM, MODE_WATER, MODE_GRIND})
        TEST_ASSERT_TRUE(look(Control::Standby, idle(page)) == Look::Normal);
}

void test_profile_adjust_and_flush_are_on_the_brew_page_only() {
    for (Control control : {Control::Profile, Control::Adjust, Control::Flush}) {
        TEST_ASSERT_TRUE(look(control, idle(MODE_BREW)) == Look::Normal);
        for (int page : {MODE_STEAM, MODE_WATER, MODE_GRIND})
            TEST_ASSERT_TRUE(look(control, idle(page)) == Look::Hidden);
    }
}

// Standby, status, menu, info and profile screens all arrive here as MODE_STANDBY.
void test_nothing_shows_off_the_mode_pages() {
    for (Control control : ALL)
        TEST_ASSERT_TRUE(look(control, idle(MODE_STANDBY)) == Look::Hidden);
}

void test_nothing_shows_in_the_adjust_view_or_over_the_confirmation() {
    State adjusting = idle(MODE_BREW);
    adjusting.adjusting = true;
    State confirming = idle(MODE_BREW);
    confirming.confirming = true;
    for (Control control : ALL) {
        TEST_ASSERT_TRUE(look(control, adjusting) == Look::Hidden);
        TEST_ASSERT_TRUE(look(control, confirming) == Look::Hidden);
    }
}

// While something runs, only standby is live: it is the way to stop everything.
void test_while_a_process_runs_only_standby_is_live() {
    for (int page : {MODE_BREW, MODE_STEAM, MODE_WATER, MODE_GRIND}) {
        State running = idle(page);
        running.active = true;
        TEST_ASSERT_TRUE(isLive(look(Control::Standby, running)));
        for (Control control : {Control::Profile, Control::Adjust, Control::Flush})
            TEST_ASSERT_FALSE(isLive(look(control, running)));
    }
    State brewing = idle(MODE_BREW);
    brewing.active = true;
    TEST_ASSERT_TRUE(look(Control::Profile, brewing) == Look::Off);
    TEST_ASSERT_TRUE(look(Control::Flush, brewing) == Look::Off);
}

void test_flush_is_amber_while_a_flush_is_recommended() {
    State recommended = idle(MODE_BREW);
    recommended.flushRecommended = true;
    TEST_ASSERT_TRUE(look(Control::Flush, recommended) == Look::Amber);
    TEST_ASSERT_TRUE(isLive(look(Control::Flush, recommended)));
    TEST_ASSERT_TRUE(look(Control::Profile, recommended) == Look::Normal);
    TEST_ASSERT_TRUE(look(Control::Standby, recommended) == Look::Normal);
    recommended.active = true;
    TEST_ASSERT_TRUE(look(Control::Flush, recommended) == Look::Off);
}

// --- What the generated buttons are told ---

void test_the_flags_say_shown_waiting_and_amber() {
    State state = idle(MODE_BREW);
    TEST_ASSERT_TRUE(flags(state).shown);
    TEST_ASSERT_FALSE(flags(state).waiting);
    TEST_ASSERT_FALSE(flags(state).flushAmber);
    state.flushRecommended = true;
    TEST_ASSERT_TRUE(flags(state).flushAmber);
    state.active = true;
    TEST_ASSERT_TRUE(flags(state).waiting);
    TEST_ASSERT_FALSE(flags(state).flushAmber); // off, not amber: the two looks never combine
    TEST_ASSERT_TRUE(flags(state).shown);
}

void test_the_flags_hide_the_controls_where_nothing_shows() {
    TEST_ASSERT_FALSE(flags(idle(MODE_STANDBY)).shown);
    State adjusting = idle(MODE_BREW);
    adjusting.adjusting = true;
    TEST_ASSERT_FALSE(flags(adjusting).shown);
    State confirming = idle(MODE_BREW);
    confirming.confirming = true;
    confirming.flushRecommended = true;
    TEST_ASSERT_FALSE(flags(confirming).shown);
    TEST_ASSERT_FALSE(flags(confirming).flushAmber);
}

// The project gives the waiting look to every control but standby: the flag must mean what look() says.
void test_waiting_is_when_look_says_off() {
    for (int page : {MODE_BREW, MODE_STEAM, MODE_WATER, MODE_GRIND}) {
        for (bool active : {false, true}) {
            State state = idle(page);
            state.active = active;
            TEST_ASSERT_TRUE(look(Control::Standby, state) == Look::Normal);
            if (page == MODE_BREW) {
                for (Control control : {Control::Profile, Control::Adjust, Control::Flush})
                    TEST_ASSERT_EQUAL(flags(state).waiting, look(control, state) == Look::Off);
            }
        }
    }
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_standby_is_on_every_mode_page);
    RUN_TEST(test_profile_adjust_and_flush_are_on_the_brew_page_only);
    RUN_TEST(test_nothing_shows_off_the_mode_pages);
    RUN_TEST(test_nothing_shows_in_the_adjust_view_or_over_the_confirmation);
    RUN_TEST(test_while_a_process_runs_only_standby_is_live);
    RUN_TEST(test_flush_is_amber_while_a_flush_is_recommended);
    RUN_TEST(test_the_flags_say_shown_waiting_and_amber);
    RUN_TEST(test_the_flags_hide_the_controls_where_nothing_shows);
    RUN_TEST(test_waiting_is_when_look_says_off);
    return UNITY_END();
}
