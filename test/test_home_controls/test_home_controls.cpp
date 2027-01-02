// Unit tests: the side buttons and page icons on the mode pages: which is shown and live when, what the generated
// buttons are told, and where the page icons sit. Where the buttons sit is checked by scripts/eez/fork_edits.py.
// Host-side, no ESP32/Arduino runtime — pio test -e native -f test_home_controls.

#include <initializer_list>
#include <unity.h>

#include "display/ui/default/HomeControlsModel.h"

using namespace home_controls;

void setUp() {}
void tearDown() {}

static const Control ALL[] = {Control::Profile, Control::Adjust, Control::Standby, Control::Flush};

static State idle(int page) { return State{page, false, false, false, false}; }

static void assertPoint(Point expected, Point actual) {
    TEST_ASSERT_EQUAL_INT(expected.x, actual.x);
    TEST_ASSERT_EQUAL_INT(expected.y, actual.y);
}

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
    TEST_ASSERT_EQUAL_INT(0, pageIcons(mode_menu::offered(false, false), idle(MODE_STANDBY)).pages.count);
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
    TEST_ASSERT_EQUAL_INT(0, pageIcons(mode_menu::offered(false, false), adjusting).pages.count);
    TEST_ASSERT_EQUAL_INT(0, pageIcons(mode_menu::offered(false, false), confirming).pages.count);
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

// --- Page icons ---

void test_three_pages_brew_in_the_middle() {
    const PageIcons icons = pageIcons(mode_menu::offered(false, false), idle(MODE_BREW));
    TEST_ASSERT_EQUAL_INT(3, icons.pages.count);
    TEST_ASSERT_EQUAL_INT(MODE_WATER, icons.pages.mode[0]);
    TEST_ASSERT_EQUAL_INT(MODE_BREW, icons.pages.mode[1]);
    TEST_ASSERT_EQUAL_INT(MODE_STEAM, icons.pages.mode[2]);
    TEST_ASSERT_EQUAL_INT(1, icons.shown);
    TEST_ASSERT_FALSE(icons.dim);
    TEST_ASSERT_EQUAL_INT(0, pageIcons(mode_menu::offered(false, false), idle(MODE_WATER)).shown);
    TEST_ASSERT_EQUAL_INT(2, pageIcons(mode_menu::offered(false, false), idle(MODE_STEAM)).shown);
}

void test_four_pages_with_a_grinder() {
    const mode_menu::Modes pages = mode_menu::offered(false, true);
    const PageIcons icons = pageIcons(pages, idle(MODE_WATER));
    TEST_ASSERT_EQUAL_INT(4, icons.pages.count);
    TEST_ASSERT_EQUAL_INT(MODE_GRIND, icons.pages.mode[0]);
    TEST_ASSERT_EQUAL_INT(1, icons.shown);
    TEST_ASSERT_EQUAL_INT(0, pageIcons(pages, idle(MODE_GRIND)).shown);
    TEST_ASSERT_EQUAL_INT(3, pageIcons(pages, idle(MODE_STEAM)).shown);
}

void test_two_pages_on_a_dual_boiler() {
    const PageIcons icons = pageIcons(mode_menu::offered(true, false), idle(MODE_STEAM));
    TEST_ASSERT_EQUAL_INT(2, icons.pages.count);
    TEST_ASSERT_EQUAL_INT(1, icons.shown);
}

// The grind page after the grinder was turned off: its icons are the pages left, none of them the shown one.
void test_no_icon_is_the_shown_one_on_a_page_no_longer_offered() {
    const PageIcons icons = pageIcons(mode_menu::offered(false, false), idle(MODE_GRIND));
    TEST_ASSERT_EQUAL_INT(3, icons.pages.count);
    TEST_ASSERT_EQUAL_INT(-1, icons.shown);
}

void test_page_icons_are_dim_while_something_runs() {
    State running = idle(MODE_WATER);
    running.active = true;
    TEST_ASSERT_TRUE(pageIcons(mode_menu::offered(false, false), running).dim);
}

// The view redraws when what the model says differs from what it drew.
void test_page_icons_compare_by_pages_shown_and_dim() {
    const mode_menu::Modes three = mode_menu::offered(false, false);
    State running = idle(MODE_BREW);
    running.active = true;
    TEST_ASSERT_TRUE(pageIcons(three, idle(MODE_BREW)) == pageIcons(three, idle(MODE_BREW)));
    TEST_ASSERT_FALSE(pageIcons(three, idle(MODE_BREW)) == pageIcons(three, idle(MODE_STEAM)));
    TEST_ASSERT_FALSE(pageIcons(three, idle(MODE_BREW)) == pageIcons(three, running));
    TEST_ASSERT_FALSE(pageIcons(three, idle(MODE_BREW)) == pageIcons(mode_menu::offered(false, true), idle(MODE_BREW)));
    TEST_ASSERT_FALSE(pageIcons(three, idle(MODE_BREW)) == pageIcons(mode_menu::offered(true, true), idle(MODE_BREW)));
}

// The owner: "make the selected one white and 25% larger and the deselected ones grey".
void test_the_shown_page_is_a_quarter_larger_and_the_text_colour() {
    TEST_ASSERT_EQUAL_INT(PAGE_ICON_SIZE * 5, PAGE_ICON_SIZE_SHOWN * 4);
    TEST_ASSERT_EQUAL_INT(PAGE_ICON_SIZE_SHOWN, pageIconSize(true));
    TEST_ASSERT_EQUAL_INT(PAGE_ICON_SIZE, pageIconSize(false));
    TEST_ASSERT_EQUAL_INT(255, pageIconShare(true, false));
    TEST_ASSERT_TRUE(pageIconShare(false, false) >= 80 && pageIconShare(false, false) <= 140); // a grey, not black or white
}

// Dimmed, every icon is darker than it was, and the shown page's is still the brighter.
void test_dimmed_icons_are_darker_and_the_shown_one_still_leads() {
    TEST_ASSERT_TRUE(pageIconShare(true, true) < pageIconShare(true, false));
    TEST_ASSERT_TRUE(pageIconShare(false, true) < pageIconShare(false, false));
    TEST_ASSERT_TRUE(pageIconShare(true, true) > pageIconShare(false, true));
    TEST_ASSERT_TRUE(pageIconShare(false, true) >= 40); // still to be seen
}

void test_page_icons_are_a_centred_row() {
    for (int count = 2; count <= mode_menu::MAX_MODES; count++) {
        TEST_ASSERT_EQUAL_INT(2 * CENTRE, pageIconCentre(0, count).x + pageIconCentre(count - 1, count).x);
        for (int i = 0; i < count; i++)
            TEST_ASSERT_EQUAL_INT(PAGE_ICONS_Y, pageIconCentre(i, count).y);
        for (int i = 1; i < count; i++)
            TEST_ASSERT_EQUAL_INT(PAGE_ICON_PITCH, pageIconCentre(i, count).x - pageIconCentre(i - 1, count).x);
    }
    assertPoint(Point{CENTRE, PAGE_ICONS_Y}, pageIconCentre(1, 3));
}

// Two neighbours never touch, whichever of them is the shown page's.
void test_neighbouring_page_icons_do_not_touch() {
    TEST_ASSERT_TRUE(PAGE_ICON_PITCH >= (PAGE_ICON_SIZE + PAGE_ICON_SIZE_SHOWN) / 2 + 8);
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
    RUN_TEST(test_three_pages_brew_in_the_middle);
    RUN_TEST(test_four_pages_with_a_grinder);
    RUN_TEST(test_two_pages_on_a_dual_boiler);
    RUN_TEST(test_no_icon_is_the_shown_one_on_a_page_no_longer_offered);
    RUN_TEST(test_page_icons_are_dim_while_something_runs);
    RUN_TEST(test_page_icons_compare_by_pages_shown_and_dim);
    RUN_TEST(test_the_shown_page_is_a_quarter_larger_and_the_text_colour);
    RUN_TEST(test_dimmed_icons_are_darker_and_the_shown_one_still_leads);
    RUN_TEST(test_page_icons_are_a_centred_row);
    RUN_TEST(test_neighbouring_page_icons_do_not_touch);
    return UNITY_END();
}
