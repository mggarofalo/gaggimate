#ifndef BOILERFAULT_H
#define BOILERFAULT_H

#include <cstdint>

// What the display says about a boiler fault: a title for the standby screen's one label, the web UI's status line
// and the bridge's log, and the instructions under it (openspec/specs/uncommanded-heat, boiler-telemetry). One place,
// so the touch screen and the web UI cannot say different things. No Arduino types (test/test_uncommanded_heat).
//
// None of these tells the owner to restart and retry. On 2026-12-27 "Temperature error, restart..." was followed by a
// restart, a second runaway and a blown thermal fuse.
namespace boiler_fault {

struct Text {
    const char *title;
    const char *detail;
};

constexpr uint8_t TRIP_SENSOR_FAULT = 2;  // TripReason in the controller's diagnostics
constexpr uint8_t TRIP_AUTOTUNE_ABORT = 3;

// The controller's thermal error (error 4), by the reason its diagnostics give. Reason 0 is a controller that gives
// none (stock firmware, or the Error frame arrived before a report): it gets the over-temperature words, the safe ones.
inline Text trip(uint8_t tripReason) {
    switch (tripReason) {
    case TRIP_SENSOR_FAULT:
        return {"Temperature sensor error", "The controller cannot read the boiler temperature and has shut the heater off. "
                                            "Check the sensor and its wiring before you restart the machine."};
    case TRIP_AUTOTUNE_ABORT:
        return {"Autotune stopped: boiler too hot",
                "The controller has shut the heater off. Let the boiler cool before you restart the machine."};
    default:
        return {"Boiler over temperature",
                "The controller has shut the heater off. Turn the steam switch off. Unplug the machine if the temperature "
                "keeps rising. Do not restart it to try again: find the cause first."};
    }
}

// The display's own finding: the boiler heated with the heater commanded off. One text whether the boiler is still
// heating or long cold, so it is true after a restart too.
inline Text uncommandedHeat() {
    return {"Heater is not obeying", "The boiler heated while the heater was commanded off. Turn the steam switch off. "
                                     "Unplug the machine if the temperature keeps rising. Do not restart it to try "
                                     "again. Heating stays off until you acknowledge this."};
}

// The fault the display shows, if any.
struct Fault {
    bool present = false;
    bool acknowledgeable = false; // the display's own finding, which the owner acknowledges; a trip ends with a restart
    Text text{"", ""};
};

// The display's own finding comes first: it is the more specific, and it is the one that needs the owner. Of the
// controller's errors only the thermal one (`thermalError`) has words of its own.
inline Fault describe(bool thermalError, uint8_t tripReason, bool uncommandedHeatLatched) {
    if (uncommandedHeatLatched)
        return {true, true, uncommandedHeat()};
    if (thermalError)
        return {true, false, trip(tripReason)};
    return {};
}

} // namespace boiler_fault

#endif // BOILERFAULT_H
