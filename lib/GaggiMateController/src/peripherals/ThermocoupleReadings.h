#ifndef THERMOCOUPLEREADINGS_H
#define THERMOCOUPLEREADINGS_H

#include "BoilerDiagnostics.h"
#include "OverTemperatureLatch.h"
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>

constexpr int MAX31855_ERROR_WINDOW = 20;
constexpr float MAX31855_MAX_ERROR_RATE = 0.5f;
constexpr int MAX31855_MAX_ERRORS = static_cast<int>(static_cast<float>(MAX31855_ERROR_WINDOW) * MAX31855_MAX_ERROR_RATE);

// What the thermocouple loop does with each sample it reads: counts failed reads over the last
// MAX31855_ERROR_WINDOW samples, filters the good ones, and feeds the filtered temperature to the
// over-temperature latch. Samples are taken before and after a trip alike; nothing here clears the latch.
// No Arduino types: test/test_thermocouple_readings covers it.
class ThermocoupleReadings {
  public:
    // Whether the sensor has failed for good (too many failed reads): the loop stops reading it.
    bool sensorFailed() const { return errorCount >= MAX31855_MAX_ERRORS; }
    // Whether the over-temperature latch has tripped. It holds until restart, and the loop keeps reading, so the
    // temperature goes on following the boiler.
    bool overTemperature() const { return latch.isTripped(); }

    // Take one sample in °C; zero or below is a failed read, and so is a sample that is not a finite number (NaN or
    // an infinity; NaN would pass a plain comparison and stay in the filter for good). Positive infinity also trips
    // the latch, as it did when it went through the filter. Returns whether the filtered temperature was updated.
    bool accept(float sample) {
        // If the window has been filled up, remove its oldest result from the error count
        if (resultCount == MAX31855_ERROR_WINDOW) {
            errorCount -= resultBuffer[bufferIndex];
        } else {
            ++resultCount;
        }
        const bool failed = !std::isfinite(sample) || sample <= 0.0f;
        lastSample = failed ? 0.0f : sample;
        resultBuffer[bufferIndex] = failed ? 1 : 0;
        errorCount += resultBuffer[bufferIndex];
        bufferIndex = (bufferIndex + 1) % MAX31855_ERROR_WINDOW;

        if (failed) {
            if (sample == std::numeric_limits<float>::infinity())
                latch.trip();
            return false;
        }
        // The first good sample is the temperature. Starting the filter at 0 made it read far below the boiler for
        // about 5 s after every restart: a boiler already over the limit tripped 13 samples late, and a setpoint
        // arriving in that time was regulated against a boiler that looked cold.
        filtered = seeded ? 0.2f * sample + 0.8f * filtered : sample;
        seeded = true;
        latch.observe(filtered);
        return true;
    }

    // The filtered temperature, whatever the error state.
    float filteredTemperature() const { return filtered; }
    // The temperature to regulate on and publish: 0 in the error state.
    float temperature() const { return isErrorState() ? 0.0f : filtered; }
    bool isErrorState() const { return filtered <= 0 || errorCount >= MAX31855_MAX_ERRORS; }
    int failedReads() const { return errorCount; }
    SensorDiagnostics diagnostics() const {
        return {lastSample, errorCount > 0, isErrorState(), latch.isTripped(), latch.peakSinceTrip()};
    }

  private:
    int errorCount = 0;
    std::array<int, MAX31855_ERROR_WINDOW> resultBuffer{};
    size_t resultCount = 0;
    size_t bufferIndex = 0;

    float filtered = .0f;
    bool seeded = false; // whether `filtered` holds a sample yet
    float lastSample = .0f;
    OverTemperatureLatch latch;
};

// One cycle of the thermocouple loop, which runs every MAX31855_UPDATE_INTERVAL. `readSample()` returns the
// sample in °C (zero or below for a failed read), `onTemperature(filtered)` is called after a good sample, and
// `onFault()` is called while the sensor has failed or the over-temperature latch is tripped, once per cycle.
// A failed sensor is not read again.
//
// The fault is reported after the sample, so the cycle whose sample trips the latch (or whose read fails the
// sensor) is the cycle that shuts the controller down, not the next one 250 ms later.
template <typename ReadSample, typename OnTemperature, typename OnFault>
void runThermocoupleCycle(ThermocoupleReadings &readings, ReadSample &&readSample, OnTemperature &&onTemperature,
                          OnFault &&onFault) {
    // After an over-temperature trip the readings go on, so the published temperature follows the boiler.
    if (!readings.sensorFailed() && readings.accept(readSample()))
        onTemperature(readings.filteredTemperature());
    // The trip holds until restart and is reported again on every cycle.
    if (readings.sensorFailed() || readings.overTemperature())
        onFault();
}

#endif // THERMOCOUPLEREADINGS_H
