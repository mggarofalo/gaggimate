// Unit tests: the side buttons and page dots on the mode pages: where they sit and which is live when.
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
    TEST_ASSERT_EQUAL_INT(0, dots(mode_menu::offered(false, false), idle(MODE_STANDBY)).count);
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
    TEST_ASSERT_EQUAL_INT(0, dots(mode_menu::offered(false, false), adjusting).count);
    TEST_ASSERT_EQUAL_INT(0, dots(mode_menu::offered(false, false), confirming).count);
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

// --- Dots ---

void test_three_pages_brew_in_the_middle() {
    const Dots shown = dots(mode_menu::offered(false, false), idle(MODE_BREW));
    TEST_ASSERT_EQUAL_INT(3, shown.count);
    TEST_ASSERT_EQUAL_INT(1, shown.lit);
    TEST_ASSERT_FALSE(shown.dim);
    TEST_ASSERT_EQUAL_INT(0, dots(mode_menu::offered(false, false), idle(MODE_WATER)).lit);
    TEST_ASSERT_EQUAL_INT(2, dots(mode_menu::offered(false, false), idle(MODE_STEAM)).lit);
}

void test_four_pages_with_a_grinder() {
    const mode_menu::Modes pages = mode_menu::offered(false, true);
    TEST_ASSERT_EQUAL_INT(4, dots(pages, idle(MODE_WATER)).count);
    TEST_ASSERT_EQUAL_INT(0, dots(pages, idle(MODE_GRIND)).lit);
    TEST_ASSERT_EQUAL_INT(1, dots(pages, idle(MODE_WATER)).lit);
    TEST_ASSERT_EQUAL_INT(3, dots(pages, idle(MODE_STEAM)).lit);
}

void test_two_pages_on_a_dual_boiler() {
    const Dots shown = dots(mode_menu::offered(true, false), idle(MODE_STEAM));
    TEST_ASSERT_EQUAL_INT(2, shown.count);
    TEST_ASSERT_EQUAL_INT(1, shown.lit);
}

// The grind page after the grinder was turned off: its dots show the pages left, none lit.
void test_no_dot_is_lit_on_a_page_no_longer_offered() {
    const Dots shown = dots(mode_menu::offered(false, false), idle(MODE_GRIND));
    TEST_ASSERT_EQUAL_INT(3, shown.count);
    TEST_ASSERT_EQUAL_INT(-1, shown.lit);
}

void test_dots_are_dim_while_something_runs() {
    State running = idle(MODE_WATER);
    running.active = true;
    TEST_ASSERT_TRUE(dots(mode_menu::offered(false, false), running).dim);
}

// The lit dot is a pixel larger and the brightest; dimmed, both are darker and the lit one still stands out.
void test_the_lit_dot_is_larger_and_brighter() {
    TEST_ASSERT_EQUAL_INT(DOT_RADIUS + 1, dotRadius(true));
    TEST_ASSERT_EQUAL_INT(DOT_RADIUS, dotRadius(false));
    TEST_ASSERT_EQUAL_INT(255, dotShare(true, false));
    TEST_ASSERT_EQUAL_INT(90, dotShare(false, false));
    TEST_ASSERT_EQUAL_INT(140, dotShare(true, true));
    TEST_ASSERT_EQUAL_INT(45, dotShare(false, true));
}

void test_dots_are_centred_under_the_title() {
    for (int count = 2; count <= mode_menu::MAX_MODES; count++) {
        TEST_ASSERT_EQUAL_INT(2 * CENTRE, dotCentre(0, count).x + dotCentre(count - 1, count).x);
        for (int i = 0; i < count; i++)
            TEST_ASSERT_EQUAL_INT(DOTS_Y, dotCentre(i, count).y);
        for (int i = 1; i < count; i++)
            TEST_ASSERT_EQUAL_INT(DOT_PITCH, dotCentre(i, count).x - dotCentre(i - 1, count).x);
    }
    assertPoint(Point{CENTRE, DOTS_Y}, dotCentre(1, 3));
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
    RUN_TEST(test_no_dot_is_lit_on_a_page_no_longer_offered);
    RUN_TEST(test_dots_are_dim_while_something_runs);
    RUN_TEST(test_the_lit_dot_is_larger_and_brighter);
    RUN_TEST(test_dots_are_centred_under_the_title);
    return UNITY_END();
}
