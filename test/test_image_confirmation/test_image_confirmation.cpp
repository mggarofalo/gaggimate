// Unit tests: when a board confirms a firmware image after an update (spec image-rollback).
// Host-side, no ESP32/Arduino runtime — pio test -e native -f test_image_confirmation.

#include <unity.h>

#include <cstdint>

#include "ImageConfirmation.h"

using namespace image_rollback;

namespace {
constexpr uint32_t WRAP = 0xFFFFFFFFu; // the last millis() value before it starts again at 0

// A clock for DisplaySession::alive that says when it was read.
struct Clock {
    uint32_t now;
    uint32_t operator()() const { return now; }
};

ControllerEvidence controllerEvidence(bool sensor, bool display) {
    ControllerEvidence e;
    e.sensorLoopRan = sensor;
    e.displaySession = display;
    return e;
}

// Everything a pending display image needs, on a machine whose controller was connected when the update began.
DisplayEvidence healthyDisplay() {
    DisplayEvidence e;
    e.tasksRunning = true;
    e.wifiHasAddress = true;
    e.updateCheckSucceeded = true;
    e.controllerRequired = true;
    e.controllerConnected = true;
    return e;
}
} // namespace

void setUp() {}
void tearDown() {}

// --- the hold ---

void test_hold_passes_only_after_the_whole_time() {
    HealthHold hold(30000);
    TEST_ASSERT_FALSE(hold.observe(true, 1000));
    TEST_ASSERT_FALSE(hold.observe(true, 1000 + 29999));
    TEST_ASSERT_TRUE(hold.observe(true, 1000 + 30000));
    TEST_ASSERT_TRUE(hold.observe(true, 1000 + 45000));
}

void test_nothing_passes_while_unhealthy() {
    HealthHold hold(30000);
    for (uint32_t now = 0; now <= 600000; now += 250)
        TEST_ASSERT_FALSE(hold.observe(false, now));
}

// The case the rule exists for: healthy for a while, then not. The count starts again.
void test_one_unhealthy_look_starts_the_count_again() {
    HealthHold hold(30000);
    TEST_ASSERT_FALSE(hold.observe(true, 0));
    TEST_ASSERT_FALSE(hold.observe(true, 29000));
    TEST_ASSERT_FALSE(hold.observe(false, 29250));
    TEST_ASSERT_FALSE(hold.observe(true, 29500));
    TEST_ASSERT_FALSE(hold.observe(true, 31000));         // 30 s since the first look, but not without a break
    TEST_ASSERT_FALSE(hold.observe(true, 29500 + 29999)); // not quite 30 s since the break
    TEST_ASSERT_TRUE(hold.observe(true, 29500 + 30000));
}

void test_hold_counts_across_the_clock_wrap() {
    HealthHold hold(30000);
    const uint32_t start = WRAP - 9999; // 10 s before the wrap
    TEST_ASSERT_FALSE(hold.observe(true, start));
    TEST_ASSERT_FALSE(hold.observe(true, WRAP));
    TEST_ASSERT_FALSE(hold.observe(true, 0));
    TEST_ASSERT_FALSE(hold.observe(true, start + 29999));
    TEST_ASSERT_TRUE(hold.observe(true, start + 30000));
}

void test_held_for_reports_the_unbroken_time() {
    HealthHold hold(30000);
    TEST_ASSERT_EQUAL_UINT32(0, hold.heldFor(500));
    hold.observe(true, 1000);
    TEST_ASSERT_EQUAL_UINT32(12000, hold.heldFor(13000));
    hold.observe(false, 14000);
    TEST_ASSERT_EQUAL_UINT32(0, hold.heldFor(15000));
}

// --- the controller's session with the display ---

void test_no_session_before_the_first_message() {
    DisplaySession session;
    TEST_ASSERT_FALSE(session.alive(Clock{0}));
    TEST_ASSERT_FALSE(session.alive(Clock{5000})); // not even when the clock is close to the initial time
}

void test_session_is_alive_while_messages_keep_coming() {
    DisplaySession session;
    session.message(10000);
    TEST_ASSERT_TRUE(session.alive(Clock{10000}));
    TEST_ASSERT_TRUE(session.alive(Clock{10000 + DISPLAY_SILENCE_MS}));
    TEST_ASSERT_FALSE(session.alive(Clock{10000 + DISPLAY_SILENCE_MS + 1}));
    session.message(20000);
    TEST_ASSERT_TRUE(session.alive(Clock{21000}));
}

void test_a_dropped_link_ends_the_session_until_the_next_message() {
    DisplaySession session;
    session.message(10000);
    session.linkDown();
    TEST_ASSERT_FALSE(session.alive(Clock{10001})); // the last message is recent, but the link it came over is gone
    session.message(12000);
    TEST_ASSERT_TRUE(session.alive(Clock{12001}));
}

// A drop and a reconnect between two looks of the main loop, or a message from the old link handled after the
// drop: the look after a drop is never alive, so the hold starts again.
void test_a_drop_is_seen_even_when_a_message_follows_at_once() {
    DisplaySession session;
    session.message(10000);
    TEST_ASSERT_TRUE(session.alive(Clock{10100}));
    session.linkDown();
    session.message(10150);
    TEST_ASSERT_FALSE(session.alive(Clock{10250}));
    TEST_ASSERT_TRUE(session.alive(Clock{10500}));
}

void test_session_across_the_clock_wrap() {
    DisplaySession session;
    session.message(WRAP - 999);
    TEST_ASSERT_TRUE(session.alive(Clock{WRAP}));
    TEST_ASSERT_TRUE(session.alive(Clock{4000}));  // 5 s later
    TEST_ASSERT_FALSE(session.alive(Clock{6000})); // 7 s later
}

// alive() reads the last message's time and then the clock. A message handled between the two is then at most a
// moment in the future of nothing: the clock is later than every time already stored.
void test_alive_reads_the_clock_after_the_last_message() {
    DisplaySession session;
    session.message(5000);
    bool clockRead = false;
    const bool alive = session.alive([&] {
        // What the comms task may do while the main loop is inside alive(): it cannot change the time already read.
        session.message(5002);
        clockRead = true;
        return static_cast<uint32_t>(5001);
    });
    TEST_ASSERT_TRUE(clockRead);
    TEST_ASSERT_TRUE(alive);
}

// --- the controller's evidence ---

void test_sensor_loop_ran_on_a_reading_or_a_fault() {
    TEST_ASSERT_FALSE(sensorLoopRan(0.0f, false, 0.0f));  // no sample yet
    TEST_ASSERT_TRUE(sensorLoopRan(93.5f, false, 93.5f)); // a good sample
    TEST_ASSERT_TRUE(sensorLoopRan(0.0f, true, 0.0f));    // a failed read: the loop ran and reported it
    TEST_ASSERT_TRUE(sensorLoopRan(0.0f, false, 88.0f));  // a sensor type without diagnostics, once it reads
}

void test_controller_waits_for_the_sensor_then_the_display() {
    TEST_ASSERT_TRUE(controllerWaitingFor(controllerEvidence(false, false)) == ControllerWaiting::Sensor);
    TEST_ASSERT_TRUE(controllerWaitingFor(controllerEvidence(false, true)) == ControllerWaiting::Sensor);
    TEST_ASSERT_TRUE(controllerWaitingFor(controllerEvidence(true, false)) == ControllerWaiting::Display);
    TEST_ASSERT_TRUE(controllerWaitingFor(controllerEvidence(true, true)) == ControllerWaiting::Nothing);
}

// The controller's whole rule, as its main loop runs it every 250 ms: a sensor sample, then a display that pings
// every 2 s. Confirmed 30 s after the first ping, not before.
void test_controller_confirms_after_thirty_seconds_of_session() {
    DisplaySession session;
    HealthHold hold(CONTROLLER_HOLD_MS);
    const uint32_t firstPing = 8000;
    uint32_t confirmedAt = 0;
    for (uint32_t now = 0; now <= 60000 && confirmedAt == 0; now += 250) {
        if (now >= firstPing && (now - firstPing) % 2000 == 0)
            session.message(now);
        const bool healthy =
            controllerWaitingFor(controllerEvidence(now >= 6000, session.alive(Clock{now}))) == ControllerWaiting::Nothing;
        if (hold.observe(healthy, now))
            confirmedAt = now;
    }
    TEST_ASSERT_EQUAL_UINT32(firstPing + CONTROLLER_HOLD_MS, confirmedAt);
}

// This week's failure, had the board survived it: the display connects, and about a second later the session is
// gone. One frame never confirms.
void test_a_single_frame_never_confirms() {
    DisplaySession session;
    HealthHold hold(CONTROLLER_HOLD_MS);
    session.message(8000);
    for (uint32_t now = 8000; now <= 600000; now += 250)
        TEST_ASSERT_FALSE(hold.observe(session.alive(Clock{now}), now));
}

void test_a_link_drop_during_the_hold_starts_it_again() {
    DisplaySession session;
    HealthHold hold(CONTROLLER_HOLD_MS);
    uint32_t confirmedAt = 0;
    for (uint32_t now = 0; now <= 120000 && confirmedAt == 0; now += 250) {
        if (now == 20000)
            session.linkDown();
        const bool linked = now < 20000 || now >= 25000; // reconnects 5 s later
        if (linked && now % 2000 == 0)
            session.message(now);
        if (hold.observe(session.alive(Clock{now}), now))
            confirmedAt = now;
    }
    TEST_ASSERT_EQUAL_UINT32(26000 + CONTROLLER_HOLD_MS, confirmedAt); // from the first ping over the new link
}

// A display that never comes: nothing is confirmed, and nothing else happens either (there is no timer to test).
void test_no_display_never_confirms() {
    DisplaySession session;
    HealthHold hold(CONTROLLER_HOLD_MS);
    for (uint32_t now = 0; now <= 3600000; now += 250)
        TEST_ASSERT_FALSE(hold.observe(
            controllerWaitingFor(controllerEvidence(true, session.alive(Clock{now}))) == ControllerWaiting::Nothing, now));
}

// --- the display's evidence ---

void test_display_with_everything_waits_for_nothing() {
    TEST_ASSERT_TRUE(displayWaitingFor(healthyDisplay()) == DisplayWaiting::Nothing);
}

void test_display_names_the_first_thing_missing() {
    DisplayEvidence e = healthyDisplay();
    e.controllerConnected = false;
    TEST_ASSERT_TRUE(displayWaitingFor(e) == DisplayWaiting::Controller);
    e.updateCheckSucceeded = false;
    TEST_ASSERT_TRUE(displayWaitingFor(e) == DisplayWaiting::UpdateCheck);
    e.wifiHasAddress = false;
    TEST_ASSERT_TRUE(displayWaitingFor(e) == DisplayWaiting::Wifi);
    e.tasksRunning = false;
    TEST_ASSERT_TRUE(displayWaitingFor(e) == DisplayWaiting::Tasks);
}

void test_each_piece_of_display_evidence_is_needed() {
    DisplayEvidence e = healthyDisplay();
    e.tasksRunning = false;
    TEST_ASSERT_TRUE(displayWaitingFor(e) == DisplayWaiting::Tasks);
    e = healthyDisplay();
    e.wifiHasAddress = false;
    TEST_ASSERT_TRUE(displayWaitingFor(e) == DisplayWaiting::Wifi);
    e = healthyDisplay();
    e.updateCheckSucceeded = false;
    TEST_ASSERT_TRUE(displayWaitingFor(e) == DisplayWaiting::UpdateCheck);
}

// A display on a bench: no controller when the update began, so none is needed to confirm.
void test_controller_is_needed_only_if_it_was_there_when_the_update_began() {
    DisplayEvidence e = healthyDisplay();
    e.controllerRequired = false;
    e.controllerConnected = false;
    TEST_ASSERT_TRUE(displayWaitingFor(e) == DisplayWaiting::Nothing);
    e.controllerRequired = true;
    TEST_ASSERT_TRUE(displayWaitingFor(e) == DisplayWaiting::Controller);
}

// Wi-Fi drops 40 s into the hold: the 60 s are counted again from when it is back.
void test_display_hold_restarts_when_wifi_drops() {
    HealthHold hold(DISPLAY_HOLD_MS);
    uint32_t confirmedAt = 0;
    for (uint32_t now = 0; now <= 300000 && confirmedAt == 0; now += 50) {
        DisplayEvidence e = healthyDisplay();
        e.wifiHasAddress = now < 40000 || now >= 45000;
        if (hold.observe(displayWaitingFor(e) == DisplayWaiting::Nothing, now))
            confirmedAt = now;
    }
    TEST_ASSERT_EQUAL_UINT32(45000 + DISPLAY_HOLD_MS, confirmedAt);
}

void test_the_hold_fits_inside_the_deadline_after_a_slow_update_check() {
    // One check that sits through the 120 s TLS timeout, the next one 30 s later, then the hold.
    TEST_ASSERT_TRUE(30000 + 120000 + PENDING_UPDATE_CHECK_INTERVAL_MS + DISPLAY_HOLD_MS < DISPLAY_DEADLINE_MS);
}

void test_update_check_interval_is_short_only_while_pending() {
    constexpr uint32_t USUAL = 30 * 60 * 1000;
    TEST_ASSERT_EQUAL_UINT32(PENDING_UPDATE_CHECK_INTERVAL_MS, updateCheckIntervalMs(true, USUAL));
    TEST_ASSERT_EQUAL_UINT32(USUAL, updateCheckIntervalMs(false, USUAL));
}

// --- what is stored and published ---

void test_stored_revert_reasons_keep_their_numbers() {
    // Kept in settings storage across the rollback: a renumbering would make the previous image report the wrong one.
    TEST_ASSERT_EQUAL(1, static_cast<int>(DisplayWaiting::Startup));
    TEST_ASSERT_EQUAL(2, static_cast<int>(DisplayWaiting::Tasks));
    TEST_ASSERT_EQUAL(3, static_cast<int>(DisplayWaiting::Wifi));
    TEST_ASSERT_EQUAL(4, static_cast<int>(DisplayWaiting::UpdateCheck));
    TEST_ASSERT_EQUAL(5, static_cast<int>(DisplayWaiting::Controller));
    TEST_ASSERT_EQUAL(6, static_cast<int>(DisplayWaiting::Hold));
}

void test_stored_reason_round_trip_and_unknown_values() {
    for (uint8_t v = 0; v <= 6; v++)
        TEST_ASSERT_EQUAL(v, static_cast<int>(displayWaitingFromStored(v)));
    TEST_ASSERT_TRUE(displayWaitingFromStored(7) == DisplayWaiting::Nothing);
    TEST_ASSERT_TRUE(displayWaitingFromStored(255) == DisplayWaiting::Nothing);
}

void test_revert_reason_keys() {
    TEST_ASSERT_EQUAL_STRING("", displayWaitingKey(DisplayWaiting::Nothing));
    TEST_ASSERT_EQUAL_STRING("startup", displayWaitingKey(DisplayWaiting::Startup));
    TEST_ASSERT_EQUAL_STRING("tasks", displayWaitingKey(DisplayWaiting::Tasks));
    TEST_ASSERT_EQUAL_STRING("wifi", displayWaitingKey(DisplayWaiting::Wifi));
    TEST_ASSERT_EQUAL_STRING("update-check", displayWaitingKey(DisplayWaiting::UpdateCheck));
    TEST_ASSERT_EQUAL_STRING("controller", displayWaitingKey(DisplayWaiting::Controller));
    TEST_ASSERT_EQUAL_STRING("hold", displayWaitingKey(DisplayWaiting::Hold));
}

void test_image_state_keys_and_wire_values() {
    TEST_ASSERT_EQUAL_STRING("unknown", imageStateKey(ImageState::Unknown));
    TEST_ASSERT_EQUAL_STRING("confirmed", imageStateKey(ImageState::Confirmed));
    TEST_ASSERT_EQUAL_STRING("pending", imageStateKey(ImageState::Pending));
    TEST_ASSERT_EQUAL_STRING("rolled-back", imageStateKey(ImageState::RolledBack));
    TEST_ASSERT_TRUE(imageStateFromWire(0) == ImageState::Unknown); // a stock controller sends nothing
    TEST_ASSERT_TRUE(imageStateFromWire(1) == ImageState::Confirmed);
    TEST_ASSERT_TRUE(imageStateFromWire(2) == ImageState::Pending);
    TEST_ASSERT_TRUE(imageStateFromWire(3) == ImageState::RolledBack);
    TEST_ASSERT_TRUE(imageStateFromWire(4) == ImageState::Unknown); // a later build's value
}

void test_an_update_is_refused_only_while_pending() {
    TEST_ASSERT_FALSE(updateAllowed(ImageState::Pending));
    TEST_ASSERT_TRUE(updateAllowed(ImageState::Confirmed));
    TEST_ASSERT_TRUE(updateAllowed(ImageState::RolledBack)); // the update can be tried again
    TEST_ASSERT_TRUE(updateAllowed(ImageState::Unknown));
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_hold_passes_only_after_the_whole_time);
    RUN_TEST(test_nothing_passes_while_unhealthy);
    RUN_TEST(test_one_unhealthy_look_starts_the_count_again);
    RUN_TEST(test_hold_counts_across_the_clock_wrap);
    RUN_TEST(test_held_for_reports_the_unbroken_time);
    RUN_TEST(test_no_session_before_the_first_message);
    RUN_TEST(test_session_is_alive_while_messages_keep_coming);
    RUN_TEST(test_a_dropped_link_ends_the_session_until_the_next_message);
    RUN_TEST(test_a_drop_is_seen_even_when_a_message_follows_at_once);
    RUN_TEST(test_session_across_the_clock_wrap);
    RUN_TEST(test_alive_reads_the_clock_after_the_last_message);
    RUN_TEST(test_sensor_loop_ran_on_a_reading_or_a_fault);
    RUN_TEST(test_controller_waits_for_the_sensor_then_the_display);
    RUN_TEST(test_controller_confirms_after_thirty_seconds_of_session);
    RUN_TEST(test_a_single_frame_never_confirms);
    RUN_TEST(test_a_link_drop_during_the_hold_starts_it_again);
    RUN_TEST(test_no_display_never_confirms);
    RUN_TEST(test_display_with_everything_waits_for_nothing);
    RUN_TEST(test_display_names_the_first_thing_missing);
    RUN_TEST(test_each_piece_of_display_evidence_is_needed);
    RUN_TEST(test_controller_is_needed_only_if_it_was_there_when_the_update_began);
    RUN_TEST(test_display_hold_restarts_when_wifi_drops);
    RUN_TEST(test_the_hold_fits_inside_the_deadline_after_a_slow_update_check);
    RUN_TEST(test_update_check_interval_is_short_only_while_pending);
    RUN_TEST(test_stored_revert_reasons_keep_their_numbers);
    RUN_TEST(test_stored_reason_round_trip_and_unknown_values);
    RUN_TEST(test_revert_reason_keys);
    RUN_TEST(test_image_state_keys_and_wire_values);
    RUN_TEST(test_an_update_is_refused_only_while_pending);
    return UNITY_END();
}
