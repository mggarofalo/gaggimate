// Unit tests: when the display reminds the owner to close the steam valve before a brew.
// Host-side, no ESP32/Arduino runtime — pio test -e native -f test_steam_valve_reminder.

#include <unity.h>

#include "display/core/SteamValveReminder.h"

void setUp() {}
void tearDown() {}

void test_not_pending_at_start() {
    SteamValveReminder reminder;
    TEST_ASSERT_FALSE(reminder.isPending());
}

void test_pending_after_steam_mode() {
    SteamValveReminder reminder;
    reminder.onModeEntered(MODE_STEAM);
    reminder.onModeEntered(MODE_BREW);
    TEST_ASSERT_TRUE(reminder.isPending());
}

void test_pending_after_the_pump_ran_in_water_mode() {
    SteamValveReminder reminder;
    reminder.onModeEntered(MODE_WATER);
    reminder.onWaterPumpStarted();
    reminder.onModeEntered(MODE_BREW);
    TEST_ASSERT_TRUE(reminder.isPending());
}

// Swiping past the water page enters the mode and nothing more.
void test_passing_through_water_mode_does_not_set_it() {
    SteamValveReminder reminder;
    reminder.onModeEntered(MODE_WATER);
    reminder.onModeEntered(MODE_BREW);
    TEST_ASSERT_FALSE(reminder.isPending());
}

// A dual boiler only ever enters these.
void test_other_modes_do_not_set_it() {
    SteamValveReminder reminder;
    reminder.onModeEntered(MODE_STANDBY);
    reminder.onModeEntered(MODE_BREW);
    reminder.onModeEntered(MODE_GRIND);
    reminder.onModeEntered(MODE_BREW);
    TEST_ASSERT_FALSE(reminder.isPending());
}

void test_standby_does_not_clear_it() {
    SteamValveReminder reminder;
    reminder.onModeEntered(MODE_STEAM);
    reminder.onModeEntered(MODE_STANDBY);
    reminder.onModeEntered(MODE_BREW);
    TEST_ASSERT_TRUE(reminder.isPending());
}

void test_a_brew_that_goes_ahead_clears_it() {
    SteamValveReminder reminder;
    reminder.onModeEntered(MODE_STEAM);
    reminder.onModeEntered(MODE_BREW);
    reminder.onBrewStarted();
    TEST_ASSERT_FALSE(reminder.isPending());
}

// Once per use of the valve: a second brew is not reminded, the next use reminds again.
void test_pending_again_after_the_next_use() {
    SteamValveReminder reminder;
    reminder.onWaterPumpStarted();
    reminder.onBrewStarted();
    reminder.onModeEntered(MODE_BREW);
    TEST_ASSERT_FALSE(reminder.isPending());
    reminder.onModeEntered(MODE_STEAM);
    TEST_ASSERT_TRUE(reminder.isPending());
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_not_pending_at_start);
    RUN_TEST(test_pending_after_steam_mode);
    RUN_TEST(test_pending_after_the_pump_ran_in_water_mode);
    RUN_TEST(test_passing_through_water_mode_does_not_set_it);
    RUN_TEST(test_other_modes_do_not_set_it);
    RUN_TEST(test_standby_does_not_clear_it);
    RUN_TEST(test_a_brew_that_goes_ahead_clears_it);
    RUN_TEST(test_pending_again_after_the_next_use);
    return UNITY_END();
}
