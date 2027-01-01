#ifndef TEMPERATUREMARGIN_H
#define TEMPERATUREMARGIN_H

#include <cmath>

// How far a boiler reading may be from its target and still count as on target. The "Temperature not stable" warning
// (WarningManager) and the shot view's temperature colour (RadialShotTemperature.h) both judge by it.
// No Arduino types, so it is unit-tested on the host (test/test_radial_shot).
namespace temperature_margin {

// The margin in °C for a target in °C: 2 °C, or 2 % of the target when that is more.
inline float of(float target) { return std::fmax(2.0f, target * 0.02f); }

} // namespace temperature_margin

#endif // TEMPERATUREMARGIN_H
