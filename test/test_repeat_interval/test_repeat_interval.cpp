// Unit tests: how often a repeated log line is due.
// Host-side, no ESP32/Arduino runtime — pio test -e native -f test_repeat_interval.

#include <unity.h>

#include <initializer_list>

#include "peripherals/RepeatInterval.h"

void setUp() {}
void tearDown() {}

void test_fault_lines_repeat_every_30_seconds() { TEST_ASSERT_EQUAL_UINT32(30000, FAULT_LOG_INTERVAL_MS); }

void test_the_first_time_is_due_whatever_the_clock_says() {
    for (uint32_t start : {0u, 1u, 29999u, 30000u, 0xFFFFFFFFu}) {
        RepeatInterval interval(30000);
        TEST_ASSERT_TRUE(interval.due(start));
    }
}

void test_nothing_is_due_within_the_interval() {
    RepeatInterval interval(30000);
    TEST_ASSERT_TRUE(interval.due(1000));
    for (uint32_t now = 1250; now < 31000; now += 250)
        TEST_ASSERT_FALSE(interval.due(now));
}

void test_it_is_due_again_once_the_interval_has_passed() {
    RepeatInterval interval(30000);
    TEST_ASSERT_TRUE(interval.due(1000));
    TEST_ASSERT_FALSE(interval.due(30999));
    TEST_ASSERT_TRUE(interval.due(31000));
    TEST_ASSERT_FALSE(interval.due(31250));
    TEST_ASSERT_TRUE(interval.due(61000));
}

// Asked four times a second for ten minutes, it is due once every 30 s: 20 times.
void test_four_calls_a_second_give_one_line_every_30_seconds() {
    RepeatInterval interval(30000);
    int lines = 0;
    for (uint32_t now = 0; now < 600000; now += 250)
        lines += interval.due(now) ? 1 : 0;
    TEST_ASSERT_EQUAL(20, lines);
}

void test_the_interval_survives_the_clock_wrapping() {
    RepeatInterval interval(30000);
    TEST_ASSERT_TRUE(interval.due(0xFFFFFFFFu - 9999u)); // 10 s before the wrap
    TEST_ASSERT_FALSE(interval.due(0xFFFFFFFFu));
    TEST_ASSERT_FALSE(interval.due(5000));  // 15 s later
    TEST_ASSERT_FALSE(interval.due(19999)); // just under 30 s later
    TEST_ASSERT_TRUE(interval.due(20000));  // 30 s later
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_fault_lines_repeat_every_30_seconds);
    RUN_TEST(test_the_first_time_is_due_whatever_the_clock_says);
    RUN_TEST(test_nothing_is_due_within_the_interval);
    RUN_TEST(test_it_is_due_again_once_the_interval_has_passed);
    RUN_TEST(test_four_calls_a_second_give_one_line_every_30_seconds);
    RUN_TEST(test_the_interval_survives_the_clock_wrapping);
    return UNITY_END();
}
