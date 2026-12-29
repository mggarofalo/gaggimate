#ifndef TEMPERATURELIMITS_H
#define TEMPERATURELIMITS_H

#include <cmath>
#include <display/core/constants.h>

// The one place that says which temperatures the display may ask a boiler for. Every source of a target (settings,
// profiles, the web API, HomeKit, the touch screen) passes through these before it reaches the controller.
// No Arduino types, so it is unit-tested on the host (test/test_temperature_limits).
namespace temperature_limits {

// A boiler target in °C. 0 means heater off; anything that is not a number is treated as off.
inline float clampTarget(float target) {
    if (!std::isfinite(target))
        return 0.0f;
    return std::fmin(std::fmax(target, static_cast<float>(MIN_TEMP)), static_cast<float>(MAX_TEMP));
}

// The highest steam target in °C, as displayed (before the sensor offset is added). TEMPORARY: the boiler overshot a
// 155 °C steam target by more than 15 °C on 2026-12-27; this stays at upstream's default of 145 °C until the repaired
// machine has produced data.
// Raise it here, up to MAX_TEMP, and nowhere else.
constexpr float STEAM_TARGET_CAP = 145.0f;

// A steam target in °C: a boiler target that also stays under the steam cap.
inline float clampSteamTarget(float target) { return std::fmin(clampTarget(target), STEAM_TARGET_CAP); }

// What to store when the steam target is set to `requested` while `stored` is in the settings. A write of the value
// already in use keeps what is stored, so a setting above the cap is not lost to the code that writes back what it
// read (entering steam mode, saving the settings page) and returns when the cap is raised.
inline int steamTargetToStore(int stored, int requested) {
    const int inUse = static_cast<int>(clampSteamTarget(static_cast<float>(stored)));
    const int wanted = static_cast<int>(clampSteamTarget(static_cast<float>(requested)));
    return wanted == inUse ? stored : wanted;
}

// The sensor offset in °C that is added to a target and subtracted from a reading.
inline int clampOffset(int offset) {
    return offset < -MAX_TEMPERATURE_OFFSET  ? -MAX_TEMPERATURE_OFFSET
           : offset > MAX_TEMPERATURE_OFFSET ? MAX_TEMPERATURE_OFFSET
                                             : offset;
}

// What the controller is told to hold: the target plus the sensor offset, still inside the range. A target of 0 stays
// 0, so the offset never turns a heater on.
inline float boilerSetpoint(float target, int offset) {
    const float clamped = clampTarget(target);
    if (clamped <= 0.0f)
        return 0.0f;
    return clampTarget(clamped + static_cast<float>(clampOffset(offset)));
}

} // namespace temperature_limits

#endif // TEMPERATURELIMITS_H
