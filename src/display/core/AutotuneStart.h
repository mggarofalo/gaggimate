#ifndef AUTOTUNESTART_H
#define AUTOTUNESTART_H

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <mutex>

#include "BoilerReport.h"

// Whether the display starts a PID autotune when asked (openspec/specs/autotune-start-check). No Arduino types, so
// it is unit-tested on the host (test/test_autotune_start).
//
// The test takes its baseline slope with the heater off for its first samples and then waits for the slope to exceed
// that baseline by 0.1 °C/s. Heat put into the boiler shortly before the start is still arriving at the sensor while
// the baseline is taken; the test then finds no reaction and runs the heater at full power until its time limit or
// the controller's 125 °C stop. So the display does not start a test while the boiler is heating.
namespace autotune_start {

// What the display can say about the boiler. Published to the web UI as `ats` in the status frame.
enum class Verdict : uint8_t {
    Unknown, // no verified report lately, or none old enough to tell the trend
    Steady,
    Heating,
};

inline const char *name(Verdict verdict) {
    switch (verdict) {
    case Verdict::Steady:
        return "steady";
    case Verdict::Heating:
        return "heating";
    default:
        return "unknown";
    }
}

// What the display did with a request to start.
enum class StartResult : uint8_t {
    Started,
    Busy,    // a process is active or the machine is not ready
    Heating, // refused: the boiler is heating
};

// Why a start was not made, as sent to the web UI; null when it was.
inline const char *reason(StartResult result) {
    switch (result) {
    case StartResult::Busy:
        return "busy";
    case StartResult::Heating:
        return "heating";
    default:
        return nullptr;
    }
}

// Only heating refuses. A verdict of Unknown starts, as upstream does for every boiler.
inline StartResult decide(bool busy, Verdict verdict) {
    if (busy)
        return StartResult::Busy;
    return verdict == Verdict::Heating ? StartResult::Heating : StartResult::Started;
}

// A verdict needs a verified report no older than this.
constexpr uint32_t MAX_REPORT_AGE_MS = 3000;
// The boiler is heating for this long after the controller last reported the heater on: heat put in during the
// boiler's dead time has not reached the sensor yet. 30 s is the longest dead time Autotune.h reckons with.
constexpr uint32_t HEATER_OFF_MS = 30000;
// It is also heating while the newest reading is more than MAX_RISE above one taken TREND_MIN_MS to TREND_MAX_MS
// earlier: 1 °C in 10 s is 0.1 °C/s, the slope the test itself takes for the heater's effect (epsilon in Autotune.h).
constexpr uint32_t TREND_MIN_MS = 10000;
constexpr uint32_t TREND_MAX_MS = 20000;
constexpr float MAX_RISE = 1.0f;
// The trend's history keeps one reading for each of these.
constexpr uint32_t SAMPLE_PERIOD_MS = 1000;

// A report whose temperature can be trusted: it carries the controller's diagnostics with no fault flag, no trip
// reason (a tripped controller keeps its reason until it restarts, also after its flags clear) and a raw temperature
// (0 means the last read failed).
inline bool verified(const boiler_report::Report &report) {
    return report.hasDiagnostics && report.diagnostics.faults == 0 && report.diagnostics.tripReason == 0 &&
           report.diagnostics.rawTemperature > 0.0f && std::isfinite(report.temperature);
}

// Follows the sensor reports and says whether the boiler is heating. Fed by the comms task, asked by the task that
// builds the status frame and the one that handles web socket requests.
class Tracker {
  public:
    // One sensor report, in the order they arrive. A report that is not verified is left out.
    void add(const boiler_report::Report &report) {
        std::lock_guard<std::mutex> lock(mutex);
        // Forget a heater that has been off for longer than matters, so that `millis()` wrapping cannot bring it back.
        if (heaterSeen && report.ms - heaterOnMs > HEATER_OFF_MS)
            heaterSeen = false;
        if (!verified(report))
            return;
        latest = {report.ms, report.temperature};
        hasLatest = true;
        if (report.diagnostics.heaterOnFraction > 0.0f) {
            heaterOnMs = report.ms;
            heaterSeen = true;
        }
        if (count == 0 || report.ms - newest().ms >= SAMPLE_PERIOD_MS) {
            head = (head + 1) % CAPACITY;
            samples[head] = latest;
            if (count < CAPACITY)
                count++;
        }
    }

    Verdict verdict(uint32_t nowMs) const {
        std::lock_guard<std::mutex> lock(mutex);
        if (!hasLatest)
            return Verdict::Unknown;
        // A report can arrive between the caller reading the clock and this taking the lock; it is not from the future.
        if (static_cast<int32_t>(nowMs - latest.ms) < 0)
            nowMs = latest.ms;
        if (nowMs - latest.ms > MAX_REPORT_AGE_MS)
            return Verdict::Unknown;
        if (heaterSeen && nowMs - heaterOnMs <= HEATER_OFF_MS)
            return Verdict::Heating;
        // The newest reading that is old enough to compare with; the history runs from new to old.
        for (size_t i = 0; i < count; i++) {
            const Sample &earlier = samples[(head + CAPACITY - i) % CAPACITY];
            const uint32_t age = latest.ms - earlier.ms;
            if (age > TREND_MAX_MS)
                break;
            if (age >= TREND_MIN_MS)
                return latest.temperature - earlier.temperature > MAX_RISE ? Verdict::Heating : Verdict::Steady;
        }
        return Verdict::Unknown;
    }

  private:
    struct Sample {
        uint32_t ms = 0;
        float temperature = 0.0f;
    };
    // Enough for a reading every SAMPLE_PERIOD_MS back to TREND_MAX_MS.
    static constexpr size_t CAPACITY = TREND_MAX_MS / SAMPLE_PERIOD_MS + 2;

    const Sample &newest() const { return samples[head]; }

    mutable std::mutex mutex;
    Sample samples[CAPACITY];
    size_t head = 0;
    size_t count = 0;
    Sample latest; // the newest verified report, whether or not the history kept it
    bool hasLatest = false;
    uint32_t heaterOnMs = 0; // when a verified report last said the heater was on
    bool heaterSeen = false;
};

} // namespace autotune_start

#endif // AUTOTUNESTART_H
