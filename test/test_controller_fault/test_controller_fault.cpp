// Unit tests: the controller's error state and its three transitions (ping, ping timeout, thermal fault).
// Host-side, no ESP32/Arduino runtime — pio test -e native -f test_controller_fault.

#include <unity.h>

#include "ControllerFault.h"

#include <atomic>
#include <thread>

void setUp() {}
void tearDown() {}

void test_a_new_controller_has_no_error() {
    const ControllerFault fault;
    TEST_ASSERT_EQUAL(ERROR_CODE_NONE, fault.code());
    TEST_ASSERT_TRUE(fault == ERROR_CODE_NONE);
}

void test_a_ping_without_an_error_changes_nothing() {
    ControllerFault fault;
    fault.pingReceived();
    TEST_ASSERT_EQUAL(ERROR_CODE_NONE, fault.code());
}

// Only the first expiry reports the transition: the caller drops the link once, not on every loop.
void test_a_ping_timeout_is_reported_once() {
    ControllerFault fault;
    TEST_ASSERT_TRUE(fault.pingTimedOut());
    TEST_ASSERT_EQUAL(ERROR_CODE_TIMEOUT, fault.code());
    TEST_ASSERT_FALSE(fault.pingTimedOut());
    TEST_ASSERT_FALSE(fault.pingTimedOut());
    TEST_ASSERT_EQUAL(ERROR_CODE_TIMEOUT, fault.code());
}

void test_a_ping_ends_a_timeout() {
    ControllerFault fault;
    fault.pingTimedOut();
    fault.pingReceived();
    TEST_ASSERT_EQUAL(ERROR_CODE_NONE, fault.code());
    TEST_ASSERT_TRUE(fault.pingTimedOut()); // and a later silence times out again
}

void test_a_thermal_fault_is_raised_once() {
    ControllerFault fault;
    TEST_ASSERT_TRUE(fault.thermalFault());
    TEST_ASSERT_EQUAL(ERROR_CODE_RUNAWAY, fault.code());
    TEST_ASSERT_FALSE(fault.thermalFault());
    TEST_ASSERT_EQUAL(ERROR_CODE_RUNAWAY, fault.code());
}

void test_a_thermal_fault_replaces_a_timeout() {
    ControllerFault fault;
    fault.pingTimedOut();
    TEST_ASSERT_TRUE(fault.thermalFault());
    TEST_ASSERT_EQUAL(ERROR_CODE_RUNAWAY, fault.code());
}

void test_a_ping_does_not_clear_a_thermal_fault() {
    ControllerFault fault;
    fault.thermalFault();
    fault.pingReceived();
    TEST_ASSERT_EQUAL(ERROR_CODE_RUNAWAY, fault.code());
}

void test_a_ping_timeout_does_not_replace_a_thermal_fault() {
    ControllerFault fault;
    fault.thermalFault();
    TEST_ASSERT_FALSE(fault.pingTimedOut());
    TEST_ASSERT_EQUAL(ERROR_CODE_RUNAWAY, fault.code());
}

// Nothing but a restart ends a thermal fault, in whatever order the other two arrive.
void test_a_thermal_fault_survives_every_later_event() {
    ControllerFault fault;
    fault.thermalFault();
    for (int i = 0; i < 100; i++) {
        if (i % 3 == 0)
            fault.pingReceived();
        if (i % 3 == 1)
            fault.pingTimedOut();
        if (i % 3 == 2)
            fault.thermalFault();
        TEST_ASSERT_EQUAL(ERROR_CODE_RUNAWAY, fault.code());
    }
}

// Two tasks send pings and ping timeouts as fast as they can while a third raises a thermal fault. With a state
// that was tested and then assigned, one of them could write NONE or TIMEOUT over the fault.
void test_a_thermal_fault_survives_pings_and_timeouts_from_other_threads() {
    for (int round = 0; round < 200; round++) {
        ControllerFault fault;
        std::atomic<bool> stop{false};
        std::thread pings([&] {
            while (!stop)
                fault.pingReceived();
        });
        std::thread timeouts([&] {
            while (!stop)
                fault.pingTimedOut();
        });
        std::this_thread::yield();
        TEST_ASSERT_TRUE(fault.thermalFault());
        for (int i = 0; i < 2000; i++)
            TEST_ASSERT_EQUAL(ERROR_CODE_RUNAWAY, fault.code());
        stop = true;
        pings.join();
        timeouts.join();
        TEST_ASSERT_EQUAL(ERROR_CODE_RUNAWAY, fault.code());
    }
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_a_new_controller_has_no_error);
    RUN_TEST(test_a_ping_without_an_error_changes_nothing);
    RUN_TEST(test_a_ping_timeout_is_reported_once);
    RUN_TEST(test_a_ping_ends_a_timeout);
    RUN_TEST(test_a_thermal_fault_is_raised_once);
    RUN_TEST(test_a_thermal_fault_replaces_a_timeout);
    RUN_TEST(test_a_ping_does_not_clear_a_thermal_fault);
    RUN_TEST(test_a_ping_timeout_does_not_replace_a_thermal_fault);
    RUN_TEST(test_a_thermal_fault_survives_every_later_event);
    RUN_TEST(test_a_thermal_fault_survives_pings_and_timeouts_from_other_threads);
    return UNITY_END();
}
