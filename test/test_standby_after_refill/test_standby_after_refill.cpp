// Unit tests: standby that waits for the boiler refill after steaming, and how long a refill may run.
// Host-side, no ESP32/Arduino runtime — pio test -e native -f test_standby_after_refill.

#include <unity.h>

#include "display/core/RefillTime.h"
#include "display/core/StandbyAfterRefill.h"

using standby_after_refill::Latch;
using standby_after_refill::leavesSteamFirst;

void setUp() {}
void tearDown() {}

void test_steam_mode_is_left_first_where_a_refill_follows() {
    TEST_ASSERT_TRUE(leavesSteamFirst(MODE_STEAM, true));
}

// Plugin off, time 0 or a dual boiler: standby straight from steam, as upstream.
void test_steam_mode_is_not_left_first_without_a_refill() {
    TEST_ASSERT_FALSE(leavesSteamFirst(MODE_STEAM, false));
}

void test_other_modes_are_never_left_first() {
    TEST_ASSERT_FALSE(leavesSteamFirst(MODE_BREW, true));
    TEST_ASSERT_FALSE(leavesSteamFirst(MODE_WATER, true));
    TEST_ASSERT_FALSE(leavesSteamFirst(MODE_GRIND, true));
    TEST_ASSERT_FALSE(leavesSteamFirst(MODE_STANDBY, true));
}

void test_standby_is_immediate_with_no_refill_running() {
    Latch latch;
    TEST_ASSERT_TRUE(latch.request(false));
    TEST_ASSERT_FALSE(latch.isWaiting());
    TEST_ASSERT_FALSE(latch.due(false));
}

void test_standby_waits_for_a_running_refill() {
    Latch latch;
    TEST_ASSERT_FALSE(latch.request(true));
    TEST_ASSERT_TRUE(latch.isWaiting());
    TEST_ASSERT_FALSE(latch.due(true));
    TEST_ASSERT_FALSE(latch.due(true));
}

// The refill's time ran out, or the owner stopped it: either way it no longer runs.
void test_standby_is_due_once_when_the_refill_has_ended() {
    Latch latch;
    latch.request(true);
    TEST_ASSERT_TRUE(latch.due(false));
    TEST_ASSERT_FALSE(latch.isWaiting());
    TEST_ASSERT_FALSE(latch.due(false));
}

void test_another_mode_change_drops_the_wish() {
    Latch latch;
    latch.request(true);
    latch.cancel();
    TEST_ASSERT_FALSE(latch.isWaiting());
    TEST_ASSERT_FALSE(latch.due(false));
}

// Nothing was asked for: the end of a refill sends nobody to standby.
void test_a_refill_that_ends_unasked_is_not_followed_by_standby() {
    Latch latch;
    TEST_ASSERT_FALSE(latch.due(true));
    TEST_ASSERT_FALSE(latch.due(false));
}

void test_a_second_request_during_the_wait_still_waits() {
    Latch latch;
    latch.request(true);
    TEST_ASSERT_FALSE(latch.request(true));
    TEST_ASSERT_TRUE(latch.due(false));
}

void test_a_refill_time_in_range_is_kept() {
    TEST_ASSERT_EQUAL(0, refill_time::clamp(0));
    TEST_ASSERT_EQUAL(5000, refill_time::clamp(5000));
    TEST_ASSERT_EQUAL(30000, refill_time::clamp(30000));
}

void test_a_refill_time_is_held_to_thirty_seconds() {
    TEST_ASSERT_EQUAL(30000, refill_time::clamp(30001));
    TEST_ASSERT_EQUAL(30000, refill_time::clamp(3600000));
}

// -1 s typed in the web UI. As an unsigned duration it was about 49 days of pump.
void test_a_negative_refill_time_runs_nothing() {
    TEST_ASSERT_EQUAL(0, refill_time::clamp(-1000));
    TEST_ASSERT_EQUAL(0, refill_time::clamp(-2147483647 - 1));
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_steam_mode_is_left_first_where_a_refill_follows);
    RUN_TEST(test_steam_mode_is_not_left_first_without_a_refill);
    RUN_TEST(test_other_modes_are_never_left_first);
    RUN_TEST(test_standby_is_immediate_with_no_refill_running);
    RUN_TEST(test_standby_waits_for_a_running_refill);
    RUN_TEST(test_standby_is_due_once_when_the_refill_has_ended);
    RUN_TEST(test_another_mode_change_drops_the_wish);
    RUN_TEST(test_a_refill_that_ends_unasked_is_not_followed_by_standby);
    RUN_TEST(test_a_second_request_during_the_wait_still_waits);
    RUN_TEST(test_a_refill_time_in_range_is_kept);
    RUN_TEST(test_a_refill_time_is_held_to_thirty_seconds);
    RUN_TEST(test_a_negative_refill_time_runs_nothing);
    return UNITY_END();
}
