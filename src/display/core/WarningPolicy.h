#ifndef WARNING_POLICY_H
#define WARNING_POLICY_H

// How a pre-brew warning is treated: how it is drawn, and whether a brew asks first
// (openspec/specs/steam-valve-reminder). No Arduino types, so the host tests cover it: test/test_warning_policy.
// WarningManager applies it; the web UI has the same rule in web/src/utils/warningTone.js.

namespace warning_policy {

// What a warning is. Not a setting: whether the machine can check the thing is a fact about the warning.
enum class Kind {
    Condition, // something the machine found wrong, or due: the tank is low, the scale is gone
    Reminder,  // something to do before the brew that the machine cannot check
};

// The level a warning is set to, as stored (WarningLevel in Settings.h, which WarningManager.cpp holds these to).
constexpr int LEVEL_OFF = 0;   // not shown
constexpr int LEVEL_SHOWN = 1; // shown
constexpr int LEVEL_ASKS = 2;  // shown, and a brew asks for confirmation first

// How it is drawn.
enum class Tone {
    Hidden,
    Reminder, // in the text colour: not a fault
    Warn,     // amber
    Error,    // red
};

// The ways a warning is treated. There is no other: what is hidden asks nothing, and a condition asks exactly when it
// is drawn as an error.
enum class Treatment {
    Hidden,
    Reminder,       // shown in the text colour
    ReminderAsking, // and a brew asks for confirmation first
    Warn,           // shown amber
    Error,          // shown red, and a brew asks for confirmation first
};

constexpr bool shown(Treatment treatment) { return treatment != Treatment::Hidden; }

// Whether a brew asks for confirmation first.
constexpr bool asks(Treatment treatment) { return treatment == Treatment::ReminderAsking || treatment == Treatment::Error; }

constexpr Tone tone(Treatment treatment) {
    return treatment == Treatment::Hidden  ? Tone::Hidden
           : treatment == Treatment::Warn  ? Tone::Warn
           : treatment == Treatment::Error ? Tone::Error
                                           : Tone::Reminder;
}

// Upstream ties asking to the error tone; here only a condition is tied so. A level that is none of the three hides,
// as upstream's tests for equality do.
constexpr Treatment treat(Kind kind, int level, bool active) {
    if (!active || (level != LEVEL_SHOWN && level != LEVEL_ASKS))
        return Treatment::Hidden;
    if (kind == Kind::Reminder)
        return level == LEVEL_ASKS ? Treatment::ReminderAsking : Treatment::Reminder;
    return level == LEVEL_ASKS ? Treatment::Error : Treatment::Warn;
}

} // namespace warning_policy

#endif // WARNING_POLICY_H
