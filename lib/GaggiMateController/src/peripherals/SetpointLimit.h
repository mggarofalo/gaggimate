#ifndef SETPOINTLIMIT_H
#define SETPOINTLIMIT_H

#include <cmath>

// Fork: the controller's own limit on the boiler setpoints it is sent, whatever sends them. No Arduino types:
// test/test_setpoint_limit covers it.

// The highest setpoint the controller regulates to, in °C as its sensor reads it (no display offset). 160 is the
// most the fork's display sends (target plus offset, limited to 160), so this changes nothing the display can ask
// for today. The value was picked as defence, not by the machine's owner: lower it here if the boiler calls for it.
// It must stay below MAX_SAFE_TEMP (TemperatureSensor.h), where the controller shuts down.
constexpr float MAX_BOILER_SETPOINT = 160.0f;

// The setpoint to use for one that was received. A setpoint that is not a finite number, or is negative, comes
// from a broken sender and means heater off (0); one above the limit is held to the limit.
inline float acceptedBoilerSetpoint(float requested) {
    if (!std::isfinite(requested) || requested < 0.0f)
        return 0.0f;
    return requested > MAX_BOILER_SETPOINT ? MAX_BOILER_SETPOINT : requested;
}

#endif // SETPOINTLIMIT_H
