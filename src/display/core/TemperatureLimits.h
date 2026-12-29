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

// The highest steam target in °C, as displayed (before the sensor offset is added).
constexpr float STEAM_TARGET_CAP = static_cast<float>(MAX_TEMP);

// A steam target in °C: a boiler target that also stays under the steam cap.
inline float clampSteamTarget(float target) { return std::fmin(clampTarget(target), STEAM_TARGET_CAP); }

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
