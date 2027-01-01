// Unit tests: the side buttons and page icons on the mode pages: where they sit, which is live when, what they look like.
// Host-side, no ESP32/Arduino runtime — pio test -e native -f test_home_controls.

#include <cmath>
#include <initializer_list>
#include <unity.h>

#include "display/ui/default/HomeControlsModel.h"

using namespace home_controls;

void setUp() {}
void tearDown() {}

static const Control ALL[] = {Control::Profile, Control::Adjust, Control::Standby, Control::Flush};

static double distance(Point a, Point b) { return std::hypot(a.x - b.x, a.y - b.y); }

static State idle(int page) { return State{page, false, false, false, false}; }

static Point onRail(int side, int slot) {
    const double angle = slot * RAIL_STEP_DEG * 3.14159265358979 / 180.0;
    return {static_cast<int>(std::lround(CENTRE + side * RAIL_RADIUS * std::cos(angle))),
            static_cast<int>(std::lround(CENTRE + RAIL_RADIUS * std::sin(angle)))};
}

static void assertPoint(Point expected, Point actual) {
    TEST_ASSERT_EQUAL_INT(expected.x, actual.x);
    TEST_ASSERT_EQUAL_INT(expected.y, actual.y);
}

// --- Where they sit ---

void test_the_table_is_the_rail() {
    assertPoint(onRail(1, -1), centre(Control::Profile));
    assertPoint(onRail(1, 0), centre(Control::Adjust));
    assertPoint(onRail(1, 1), centre(Control::Standby));
    assertPoint(onRail(-1, 0), centre(Control::Flush));
}

void test_the_stack_reads_profile_adjust_standby_from_the_top_on_the_right() {
    TEST_ASSERT_TRUE(centre(Control::Profile).y < centre(Control::Adjust).y);
    TEST_ASSERT_TRUE(centre(Control::Adjust).y < centre(Control::Standby).y);
    for (Control control : {Control::Profile, Control::Adjust, Control::Standby})
        TEST_ASSERT_TRUE(centre(control).x > CENTRE + 100);
    TEST_ASSERT_TRUE(centre(Control::Flush).x < CENTRE - 100);
}

void test_every_touch_area_is_inside_the_ticks() {
    const Point middle{CENTRE, CENTRE};
    for (Control control : ALL)
        TEST_ASSERT_TRUE(distance(centre(control), middle) + TARGET_RADIUS <= TICKS_INNER - 10);
}

void test_no_two_touch_areas_overlap() {
    for (Control a : ALL) {
        for (Control b : ALL) {
            if (a != b)
                TEST_ASSERT_TRUE(distance(centre(a), centre(b)) >= 2 * TARGET_RADIUS + 30);
        }
    }
}

void test_standby_keeps_clear_of_the_start_control() {
    TEST_ASSERT_TRUE(distance(centre(Control::Standby), Point{START_X, START_Y}) >= 130);
}

void test_a_button_is_drawn_inside_its_touch_area() { TEST_ASSERT_TRUE(BUTTON_RADIUS <= TARGET_RADIUS); }

// The caption sits under its button, clear of the ticks and of the start control's row.
void test_the_flush_caption_is_under_its_button() {
    const Point caption = captionCentre(Control::Flush);
    TEST_ASSERT_EQUAL_INT(centre(Control::Flush).x, caption.x);
    TEST_ASSERT_TRUE(caption.y > centre(Control::Flush).y + BUTTON_RADIUS);
    TEST_ASSERT_TRUE(distance(caption, Point{CENTRE, CENTRE}) + 20 <= TICKS_INNER);
    TEST_ASSERT_TRUE(caption.y + 10 < START_Y - 40);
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

// The row, at its widest (four pages, an end one shown), is inside the ring of ticks and clear of every button.
void test_the_row_of_page_icons_is_inside_the_ticks_and_clear_of_the_buttons() {
    const double halfDiagonal = PAGE_ICON_SIZE_SHOWN * std::sqrt(2.0) / 2;
    for (int count = 2; count <= mode_menu::MAX_MODES; count++) {
        for (int i = 0; i < count; i++) {
            const Point at = pageIconCentre(i, count);
            TEST_ASSERT_TRUE(distance(at, Point{CENTRE, CENTRE}) + halfDiagonal <= TICKS_INNER);
            for (Control control : ALL)
                TEST_ASSERT_TRUE(distance(at, centre(control)) >= TARGET_RADIUS + halfDiagonal);
        }
    }
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_the_table_is_the_rail);
    RUN_TEST(test_the_stack_reads_profile_adjust_standby_from_the_top_on_the_right);
    RUN_TEST(test_every_touch_area_is_inside_the_ticks);
    RUN_TEST(test_no_two_touch_areas_overlap);
    RUN_TEST(test_standby_keeps_clear_of_the_start_control);
    RUN_TEST(test_a_button_is_drawn_inside_its_touch_area);
    RUN_TEST(test_the_flush_caption_is_under_its_button);
    RUN_TEST(test_standby_is_on_every_mode_page);
    RUN_TEST(test_profile_adjust_and_flush_are_on_the_brew_page_only);
    RUN_TEST(test_nothing_shows_off_the_mode_pages);
    RUN_TEST(test_nothing_shows_in_the_adjust_view_or_over_the_confirmation);
    RUN_TEST(test_while_a_process_runs_only_standby_is_live);
    RUN_TEST(test_flush_is_amber_while_a_flush_is_recommended);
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
    RUN_TEST(test_the_row_of_page_icons_is_inside_the_ticks_and_clear_of_the_buttons);
    return UNITY_END();
}
