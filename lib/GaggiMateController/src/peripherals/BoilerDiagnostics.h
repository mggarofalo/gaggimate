#ifndef BOILERDIAGNOSTICS_H
#define BOILERDIAGNOSTICS_H

#include <cstdint>

// What a boiler's temperature sensor and the controller know beyond the published temperature, as sent in
// SensorData.diagnostics. No Arduino types: test/test_boiler_diagnostics covers it.

// A temperature sensor's own view. A sensor type that keeps none of this reports the defaults.
struct SensorDiagnostics {
    float rawTemperature = 0.0f;  // latest unfiltered sample in °C; 0 when the latest read failed
    bool readErrors = false;      // at least one failed read in the sensor's error window
    bool errorState = false;      // the sensor is in its error state
    bool overTemperature = false; // the over-temperature latch has tripped
    float peakSinceTrip = 0.0f;   // highest filtered temperature in °C from the trip onwards; 0 before a trip
};

// Bits of BoilerDiagnostics.faults in gaggimate.proto.
constexpr uint32_t BOILER_FAULT_READ_ERRORS = 1u << 0;
constexpr uint32_t BOILER_FAULT_SENSOR_ERROR = 1u << 1;
constexpr uint32_t BOILER_FAULT_OVER_TEMPERATURE = 1u << 2;

inline uint32_t boilerFaultBits(const SensorDiagnostics &sensor) {
    return (sensor.readErrors ? BOILER_FAULT_READ_ERRORS : 0u) | (sensor.errorState ? BOILER_FAULT_SENSOR_ERROR : 0u) |
           (sensor.overTemperature ? BOILER_FAULT_OVER_TEMPERATURE : 0u);
}

// Why the controller shut down for a thermal fault. Values match gaggimate.TripReason.
enum class TripReason : uint8_t {
    None = 0,
    OverTemperature = 1, // the thermocouple's over-temperature latch tripped
    SensorFault = 2,     // a temperature sensor failed
    AutotuneAbort = 3,   // the heater aborted an autotune
};

// The reason behind a sensor's error callback: over temperature if its latch has tripped, else the sensor failed.
inline TripReason sensorTripReason(const SensorDiagnostics &sensor) {
    return sensor.overTemperature ? TripReason::OverTemperature : TripReason::SensorFault;
}

// Holds the first reason given and ignores every later one; only a restart clears it.
class TripRecord {
  public:
    void record(TripReason why) {
        if (reason == TripReason::None)
            reason = why;
    }
    TripReason first() const { return reason; }

  private:
    TripReason reason = TripReason::None;
};

#endif // BOILERDIAGNOSTICS_H
