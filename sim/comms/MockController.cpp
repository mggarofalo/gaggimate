#include "MockController.h"

#include "SdlDriver.h"
#include <Arduino.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

void MockController::begin() {
    active = true;
    lastUpdateMs = millis();
    if (const char *path = getenv("GAGGIMATE_SIM_REPLAY"))
        loadReplay(path);
}

void MockController::loadReplay(const char *path) {
    FILE *file = fopen(path, "r");
    if (file == nullptr) {
        fprintf(stderr, "GAGGIMATE_SIM_REPLAY: cannot read %s\n", path);
        return;
    }
    char line[256];
    while (fgets(line, sizeof(line), file) != nullptr) {
        ReplaySample sample{0, 0.0f, 0.0f, 0.0f, -1.0f};
        float ms = 0.0f;
        const int fields =
            sscanf(line, "%f,%f,%f,%f,%f", &ms, &sample.temperature, &sample.pressure, &sample.flow, &sample.weight);
        if (fields < 4)
            continue; // a heading, or a line that is not a sample
        sample.ms = static_cast<uint32_t>(ms);
        replayWeighs = replayWeighs || fields == 5;
        replay.push_back(sample);
    }
    fclose(file);
    if (replay.empty())
        return;
    temperature = replay.front().temperature; // the boiler is where the recording starts
    if (replayWeighs)
        g_simScaleTarget = 0.0f; // the scale is on, with nothing on it
}

// The recording's values for now, on the straight line between its two samples around now. The cup goes on filling to
// the recording's end after the valve closes, as a real one does while the puck drips.
void MockController::applyReplay(uint32_t now) {
    if (brewValveOpen && !replaying) {
        replayStartMs = now;
        replayStarted = true;
    }
    replaying = brewValveOpen;
    if (!replaying)
        pressure = flow = 0.0f;
    if (!replayStarted) {
        temperature = replay.front().temperature; // the boiler waits where the recording starts
        return;
    }
    const uint32_t at = now - replayStartMs;
    size_t i = 0;
    while (i + 1 < replay.size() && replay[i + 1].ms <= at)
        i++;
    const ReplaySample &from = replay[i];
    const ReplaySample &to = replay[i + 1 < replay.size() ? i + 1 : i];
    const float part =
        to.ms > from.ms && at > from.ms ? std::min(1.0f, static_cast<float>(at - from.ms) / (to.ms - from.ms)) : 0.0f;
    if (replayWeighs)
        g_simScaleTarget = g_simScaleOffset + from.weight + (to.weight - from.weight) * part;
    if (!replaying)
        return;
    temperature = from.temperature + (to.temperature - from.temperature) * part;
    pressure = from.pressure + (to.pressure - from.pressure) * part;
    flow = from.flow + (to.flow - from.flow) * part;
}

void MockController::setBoiler(const BoilerCommand &c) {
    if (c.mode == BoilerControlMode::Temperature && c.index == 0)
        targetTemp = c.setpoint;
}

void MockController::setPump(const PumpCommand &c) {
    pumpMode = c.mode;
    pumpPower = c.power;
    targetPressure = c.pressure;
    targetFlow = c.flow;
}

void MockController::setRelay(const RelayCommand &c) {
    if (c.index == 0)
        brewValveOpen = c.open;
}

void MockController::update() {
    if (!active)
        return;
    uint32_t now = millis();
    float dt = (now - lastUpdateMs) / 1000.0f;
    if (dt <= 0.0f)
        return;
    if (dt > 0.5f)
        dt = 0.5f; // clamp scheduling gaps so the model can't jump
    lastUpdateMs = now;

    // First-order approach to the boiler setpoint (or back to ambient when off).
    const float tau = targetTemp > 0.0f ? 12.0f : 90.0f;
    const float dest = targetTemp > 0.0f ? targetTemp : ambient;
    // Fork: no faster than a real heater at full power. The display's uncommanded-heat rule allows 2 °C for a second
    // of commanded heat, and this model followed its setpoint at up to 6 °C a second.
    const float gain = std::min((dest - temperature) * (1.0f - expf(-dt / tau)), MAX_HEATING_RATE * dt);
    temperature += rogueHeat ? dt : gain; // fork: a heater nothing commands adds 1 °C a second, like the real one

    // The pump is "active" when the display asks for any drive.
    const bool pumpActive = pumpPower > 1.0f || targetPressure > 0.1f || targetFlow > 0.1f;
    float pDest = 0.0f, fDest = 0.0f;
    if (pumpActive) {
        if (pumpMode == PumpControlMode::Pressure) {
            pDest = targetPressure;
            fDest = std::max(0.5f, 4.0f - targetPressure * 0.3f);
        } else if (pumpMode == PumpControlMode::Flow) {
            fDest = targetFlow;
            pDest = std::min(11.0f, targetFlow * 4.0f);
        } else {                                                          // power
            pDest = pumpPower / 100.0f * (brewValveOpen ? 10.0f : 12.0f); // closed valve: deadhead up to the OPV
            fDest = std::max(0.3f, pumpPower / 40.0f);
        }
    }
    pressure += (pDest - pressure) * (1.0f - expf(-dt / 0.4f));
    flow += (fDest - flow) * (1.0f - expf(-dt / 0.4f));
    if (!replay.empty())
        applyReplay(now);

    // Water reaches the cup (scale) only with the brew valve open.
    if (brewValveOpen && flow > 0.05f)
        weight += flow * dt; // ~1 ml ≈ 1 g

    if (now - lastSensorMs >= 100) {
        lastSensorMs = now;
        const float puckResistance = flow > 0.05f ? pressure / flow : 0.0f;
        if (onSensor)
            onSensor(temperature, temperature + 40.0f, pressure, flow, flow, puckResistance, pumpPower,
                     constrain(gain * 100.0, 0.0f, 100.0f), 0.0f);
        if (onVolumetric)
            onVolumetric(weight);
    }
    if (now - lastTofMs >= 1000) {
        lastTofMs = now;
        if (onTof)
            onTof(40); // mm to the water surface — a comfortably full tank
    }
}
