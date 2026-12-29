#ifndef HEATERTELEMETRY_H
#define HEATERTELEMETRY_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <mutex>

// What a heater is really doing, as opposed to what its controller last computed. No Arduino types:
// test/test_heater_telemetry covers it.

// The heater power to publish: the control output while the heater regulates (PID or autotune), and 0 while it
// holds its pin off, whatever the control output was left at.
inline float reportedHeaterPower(bool regulating, float controlOutputPercent) { return regulating ? controlOutputPercent : 0.0f; }

// Integrates the time a heater's output pin is held on, from the writes to the pin. Times are millis() values;
// they and the total wrap, and differences stay right. Safe to call from several tasks.
class HeaterOutputMeter {
  public:
    // The pin was written at `nowMs`.
    void record(bool on, uint32_t nowMs) {
        std::lock_guard<std::mutex> lock(mutex);
        accrue(nowMs);
        this->on = on;
    }

    // Total milliseconds the pin has been on, up to `nowMs`.
    uint32_t onTimeMs(uint32_t nowMs) {
        std::lock_guard<std::mutex> lock(mutex);
        accrue(nowMs);
        return total;
    }

  private:
    // A caller can read the clock, lose the processor to another caller, and arrive with an older time: that
    // time has been accounted for already.
    void accrue(uint32_t nowMs) {
        if (!started) {
            started = true;
            since = nowMs;
            return;
        }
        const int32_t elapsed = static_cast<int32_t>(nowMs - since);
        if (elapsed <= 0)
            return;
        if (on)
            total += static_cast<uint32_t>(elapsed);
        since = nowMs;
    }

    std::mutex mutex;
    bool started = false;
    bool on = false;
    uint32_t since = 0;
    uint32_t total = 0;
};

// The fraction of time a heater was on over the last PERIODS reports. The heater's pulse-width window is one
// second and a report goes out about every 250 ms, so four reports make each value the duty over one window,
// whichever report a reader happens to sample.
class TrailingOnFraction {
  public:
    static constexpr size_t PERIODS = 4;

    // Call once per report with the time and the meter's total. Returns 0..1; 0 for the first report.
    float sample(uint32_t nowMs, uint32_t onTimeMs) {
        float fraction = 0.0f;
        if (count > 0) {
            const Sample &oldest = samples[count < PERIODS ? 0 : next];
            const uint32_t elapsed = nowMs - oldest.atMs;
            const uint32_t on = onTimeMs - oldest.onTimeMs;
            if (elapsed > 0)
                fraction = on >= elapsed ? 1.0f : static_cast<float>(on) / static_cast<float>(elapsed);
        }
        samples[next] = {nowMs, onTimeMs};
        next = (next + 1) % PERIODS;
        if (count < PERIODS)
            ++count;
        return fraction;
    }

  private:
    struct Sample {
        uint32_t atMs;
        uint32_t onTimeMs;
    };
    std::array<Sample, PERIODS> samples{};
    size_t next = 0;
    size_t count = 0;
};

#endif // HEATERTELEMETRY_H
