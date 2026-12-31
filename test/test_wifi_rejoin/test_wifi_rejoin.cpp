// Unit tests: when a display in setup mode tries the home network again.
// Host-side, no ESP32/Arduino runtime — pio test -e native -f test_wifi_rejoin.

#include <unity.h>

#include "display/core/WifiRejoin.h"

using wifi_rejoin::Rejoin;
using wifi_rejoin::RETRY_INTERVAL_MS;

void setUp() {}
void tearDown() {}

// No credentials, or joined at boot: never armed, so no attempt however long it waits.
void test_unarmed_never_attempts() {
    Rejoin rejoin;
    TEST_ASSERT_FALSE(rejoin.armed());
    TEST_ASSERT_FALSE(rejoin.attemptDue(0, false, false));
    TEST_ASSERT_FALSE(rejoin.attemptDue(3600000, false, false));
}

void test_first_attempt_is_one_interval_after_the_window() {
    Rejoin rejoin;
    rejoin.arm(10000);
    TEST_ASSERT_TRUE(rejoin.armed());
    TEST_ASSERT_FALSE(rejoin.attemptDue(10000, false, false));
    TEST_ASSERT_FALSE(rejoin.attemptDue(10000 + RETRY_INTERVAL_MS - 1, false, false));
    TEST_ASSERT_TRUE(rejoin.attemptDue(10000 + RETRY_INTERVAL_MS, false, false));
}

void test_attempts_are_one_interval_apart() {
    Rejoin rejoin;
    rejoin.arm(0);
    TEST_ASSERT_TRUE(rejoin.attemptDue(RETRY_INTERVAL_MS, false, false));
    TEST_ASSERT_FALSE(rejoin.attemptDue(RETRY_INTERVAL_MS + 1, false, false)); // the attempt just started
    TEST_ASSERT_FALSE(rejoin.attemptDue(2 * RETRY_INTERVAL_MS - 1, false, false));
    TEST_ASSERT_TRUE(rejoin.attemptDue(2 * RETRY_INTERVAL_MS, false, false));
}

// Wrong credentials: every attempt fails and nothing disarms it, so it keeps going at the same pace.
void test_keeps_trying_while_armed() {
    Rejoin rejoin;
    rejoin.arm(0);
    int attempts = 0;
    for (uint32_t now = 0; now <= 3600000; now += 1000)
        attempts += rejoin.attemptDue(now, false, false) ? 1 : 0;
    TEST_ASSERT_EQUAL(3600000 / RETRY_INTERVAL_MS, attempts);
}

void test_no_attempt_while_a_client_is_on_the_access_point() {
    Rejoin rejoin;
    rejoin.arm(0);
    for (uint32_t now = 0; now <= 300000; now += 1000)
        TEST_ASSERT_FALSE(rejoin.attemptDue(now, true, false));
}

void test_attempt_starts_at_once_when_the_client_leaves() {
    Rejoin rejoin;
    rejoin.arm(0);
    TEST_ASSERT_FALSE(rejoin.attemptDue(300000, true, false));
    TEST_ASSERT_TRUE(rejoin.attemptDue(300001, false, false));
}

// A held attempt is not counted as started: the interval runs from the last real attempt.
void test_a_hold_does_not_restart_the_interval() {
    Rejoin rejoin;
    rejoin.arm(0);
    TEST_ASSERT_TRUE(rejoin.attemptDue(RETRY_INTERVAL_MS, false, false));
    TEST_ASSERT_FALSE(rejoin.attemptDue(RETRY_INTERVAL_MS + 10000, true, false)); // client arrives
    TEST_ASSERT_FALSE(rejoin.attemptDue(RETRY_INTERVAL_MS + 20000, false, false)); // gone, but 20 s since the attempt
    TEST_ASSERT_TRUE(rejoin.attemptDue(2 * RETRY_INTERVAL_MS, false, false));
}

void test_no_attempt_during_a_firmware_update() {
    Rejoin rejoin;
    rejoin.arm(0);
    TEST_ASSERT_FALSE(rejoin.attemptDue(RETRY_INTERVAL_MS, false, true));
    TEST_ASSERT_FALSE(rejoin.attemptDue(10 * RETRY_INTERVAL_MS, false, true));
    TEST_ASSERT_TRUE(rejoin.attemptDue(10 * RETRY_INTERVAL_MS + 1, false, false));
}

void test_disarmed_after_the_join() {
    Rejoin rejoin;
    rejoin.arm(0);
    rejoin.disarm();
    TEST_ASSERT_FALSE(rejoin.armed());
    TEST_ASSERT_FALSE(rejoin.attemptDue(10 * RETRY_INTERVAL_MS, false, false));
}

// millis() wraps after 49.7 days; an interval that straddles the wrap is still 30 s.
void test_interval_across_the_millis_wrap() {
    Rejoin rejoin;
    const uint32_t start = UINT32_MAX - 9999; // 10 s before the wrap
    rejoin.arm(start);
    TEST_ASSERT_FALSE(rejoin.attemptDue(UINT32_MAX, false, false));
    TEST_ASSERT_FALSE(rejoin.attemptDue(19999, false, false)); // 29.999 s after arming
    TEST_ASSERT_TRUE(rejoin.attemptDue(20000, false, false));  // 30 s
    TEST_ASSERT_FALSE(rejoin.attemptDue(20001, false, false));
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_unarmed_never_attempts);
    RUN_TEST(test_first_attempt_is_one_interval_after_the_window);
    RUN_TEST(test_attempts_are_one_interval_apart);
    RUN_TEST(test_keeps_trying_while_armed);
    RUN_TEST(test_no_attempt_while_a_client_is_on_the_access_point);
    RUN_TEST(test_attempt_starts_at_once_when_the_client_leaves);
    RUN_TEST(test_a_hold_does_not_restart_the_interval);
    RUN_TEST(test_no_attempt_during_a_firmware_update);
    RUN_TEST(test_disarmed_after_the_join);
    RUN_TEST(test_interval_across_the_millis_wrap);
    return UNITY_END();
}
