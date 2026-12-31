// Unit tests: when the controller's ping watchdog considers the display silent for too long.
// Host-side, no ESP32/Arduino runtime — pio test -e native -f test_ping_watchdog.

#include <unity.h>

#include <cstdint>

#include "PingWatchdog.h"

namespace {
constexpr double TIMEOUT_SECONDS = 20.0;
constexpr uint32_t WRAP = 0xFFFFFFFFu; // the last millis() value before it starts again at 0
} // namespace

void setUp() {}
void tearDown() {}

void test_a_ping_just_now_is_not_overdue() {
    TEST_ASSERT_FALSE(pingOverdue(5000, 5000, TIMEOUT_SECONDS));
    TEST_ASSERT_FALSE(pingOverdue(5001, 5000, TIMEOUT_SECONDS));
}

// Whole seconds, as before: 20.999 s of silence is not yet more than 20.
void test_overdue_from_21_seconds_of_silence() {
    TEST_ASSERT_FALSE(pingOverdue(1000 + 20000, 1000, TIMEOUT_SECONDS));
    TEST_ASSERT_FALSE(pingOverdue(1000 + 20999, 1000, TIMEOUT_SECONDS));
    TEST_ASSERT_TRUE(pingOverdue(1000 + 21000, 1000, TIMEOUT_SECONDS));
    TEST_ASSERT_TRUE(pingOverdue(1000 + 3600000, 1000, TIMEOUT_SECONDS));
}

// The audit's case: the last ping came before millis() wrapped and the display died. The old guard
// (lastPingTime < now) was false from the wrap on, so the watchdog never fired.
void test_a_display_that_dies_before_the_clock_wraps_is_timed_out_after_it() {
    const uint32_t lastPing = WRAP - 4999; // 5 s before the wrap
    TEST_ASSERT_FALSE(pingOverdue(WRAP, lastPing, TIMEOUT_SECONDS));
    TEST_ASSERT_FALSE(pingOverdue(0, lastPing, TIMEOUT_SECONDS));     // 5 s of silence
    TEST_ASSERT_FALSE(pingOverdue(15999, lastPing, TIMEOUT_SECONDS)); // 20.999 s
    TEST_ASSERT_TRUE(pingOverdue(16000, lastPing, TIMEOUT_SECONDS));  // 21 s
    TEST_ASSERT_TRUE(pingOverdue(600000, lastPing, TIMEOUT_SECONDS));
}

void test_pings_on_both_sides_of_the_wrap_keep_the_watchdog_quiet() {
    uint32_t lastPing = WRAP - 2999;
    for (int i = 0; i < 10; i++) {
        const uint32_t now = lastPing + 1000; // wraps on the way
        TEST_ASSERT_FALSE(pingOverdue(now, lastPing, TIMEOUT_SECONDS));
        lastPing = now;
    }
}

// Every second of a silence that starts 30 s before the wrap: overdue from the 21st second, without a gap.
void test_no_gap_in_the_timeout_across_the_wrap() {
    const uint32_t lastPing = WRAP - 29999;
    for (uint32_t silence = 0; silence <= 120000; silence += 250)
        TEST_ASSERT_EQUAL(silence >= 21000, pingOverdue(lastPing + silence, lastPing, TIMEOUT_SECONDS));
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_a_ping_just_now_is_not_overdue);
    RUN_TEST(test_overdue_from_21_seconds_of_silence);
    RUN_TEST(test_a_display_that_dies_before_the_clock_wraps_is_timed_out_after_it);
    RUN_TEST(test_pings_on_both_sides_of_the_wrap_keep_the_watchdog_quiet);
    RUN_TEST(test_no_gap_in_the_timeout_across_the_wrap);
    return UNITY_END();
}
