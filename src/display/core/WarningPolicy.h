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

struct Treatment {
    Tone tone;
    bool asks; // a brew asks for confirmation first

    constexpr bool shown() const { return tone != Tone::Hidden; }
};

// Upstream ties asking to the error tone; here only a condition is tied so. A level that is none of the three hides,
// as upstream's tests for equality do.
constexpr Treatment treat(Kind kind, int level, bool active) {
    if (!active || (level != LEVEL_SHOWN && level != LEVEL_ASKS))
        return {Tone::Hidden, false};
    const bool asks = level == LEVEL_ASKS;
    if (kind == Kind::Reminder)
        return {Tone::Reminder, asks};
    return {asks ? Tone::Error : Tone::Warn, asks};
}

} // namespace warning_policy

#endif // WARNING_POLICY_H
