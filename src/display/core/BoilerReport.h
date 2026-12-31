#ifndef BOILERREPORT_H
#define BOILERREPORT_H

#include <cstdint>
#include <mutex>

// One sensor report from the controller as the display keeps it for the web socket and the flight recorder
// (openspec/specs/boiler-telemetry, flight-recorder). No Arduino types, so it is unit-tested on the host
// (test/test_flight_recorder).
namespace boiler_report {

// The controller's diagnostics (SensorData.diagnostics), unchanged: temperatures are the controller's own, in °C, with
// the display's sensor offset still in them.
struct Diagnostics {
    float rawTemperature = 0.0f;   // latest unfiltered sample; 0 = the latest read failed
    float setpoint = 0.0f;         // what the controller holds for the heater; 0 = none
    float heaterOnFraction = 0.0f; // 0..1 over about the last second
    float peakSinceTrip = 0.0f;    // highest temperature since the over-temperature trip; 0 = not tripped
    uint8_t faults = 0;            // 1 failed reads, 2 sensor in error, 4 over-temperature tripped
    uint8_t tripReason = 0;        // 0 none, 1 over temperature, 2 sensor fault, 3 autotune abort
};

constexpr uint8_t FAULT_OVER_TEMPERATURE = 4;

// The controller has shut down for a thermal fault (it sets the reason before it sends error 4), or its
// over-temperature latch has tripped and the shutdown follows within one sensor cycle. Neither clears until the
// controller restarts.
inline bool showsTrip(const Diagnostics &d) { return d.tripReason != 0 || (d.faults & FAULT_OVER_TEMPERATURE) != 0; }

struct Report {
    uint32_t ms = 0;          // display uptime when the report arrived
    float temperature = 0.0f; // as displayed: the offset subtracted
    float target = 0.0f;      // as displayed: before the offset is added
    float pressure = 0.0f;
    float heaterPower = 0.0f;
    Diagnostics diagnostics; // meaningful only with hasDiagnostics
    uint8_t mode = 0;
    bool hasDiagnostics = false;
};

// Diagnostics older than this are not published: the controller stopped sending them or the link is down.
constexpr uint32_t DIAGNOSTICS_MAX_AGE_MS = 2000;

// The newest diagnostics, written by the comms task and read by the task that builds the web socket's status frame.
class LatestDiagnostics {
  public:
    void set(bool present, const Diagnostics &diagnostics, uint32_t nowMs) {
        std::lock_guard<std::mutex> lock(mutex);
        this->present = present;
        this->diagnostics = diagnostics;
        at = nowMs;
    }

    // False when there is nothing to publish: the newest report had none, or they are stale.
    bool get(uint32_t nowMs, Diagnostics *out) const {
        std::lock_guard<std::mutex> lock(mutex);
        if (!present || nowMs - at > DIAGNOSTICS_MAX_AGE_MS)
            return false;
        *out = diagnostics;
        return true;
    }

  private:
    mutable std::mutex mutex;
    Diagnostics diagnostics;
    uint32_t at = 0;
    bool present = false;
};

} // namespace boiler_report

#endif // BOILERREPORT_H
