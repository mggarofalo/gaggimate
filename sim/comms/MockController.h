// Simulated controller board: a small thermal + hydraulic model that reacts to
// the boiler/pump/relay commands the display sends and emits sensor telemetry.
#pragma once

#include "GaggiMateComm.h"
#include <cstdint>
#include <functional>
#include <vector>

class MockController {
  public:
    using SensorFn = std::function<void(float temp, float temp2, float pressure, float puckFlow, float pumpFlow,
                                        float puckResistance, float pumpPower, float heaterPower, float waterPumped)>;
    using VolumetricFn = std::function<void(float volume)>;
    using TofFn = std::function<void(uint32_t distance)>;

    void begin();
    void update();

    void setBoiler(const BoilerCommand &c);
    void setPump(const PumpCommand &c);
    void setRelay(const RelayCommand &c);
    void tareScale() { weight = 0.0f; }
    // Fork: the heater is powered whatever the boiler command says, as when the steam switch feeds it around the relay.
    void setRogueHeat(bool on) { rogueHeat = on; }
    static constexpr float MAX_HEATING_RATE = 1.2f; // fork: °C a second, the machine's own at full power

    SensorFn onSensor;
    VolumetricFn onVolumetric;
    TofFn onTof;

  private:
    bool active = false;
    uint32_t lastUpdateMs = 0;
    uint32_t lastSensorMs = 0;
    uint32_t lastTofMs = 0;

    float ambient = 21.0f;
    float temperature = 21.0f;
    float targetTemp = 0.0f; // boiler setpoint (0 = off)
    bool rogueHeat = false;

    PumpControlMode pumpMode = PumpControlMode::Power;
    float pumpPower = 0.0f;      // 0..100
    float targetPressure = 0.0f; // bar
    float targetFlow = 0.0f;     // ml/s
    bool brewValveOpen = false;

    float pressure = 0.0f; // bar
    float flow = 0.0f;     // ml/s
    float weight = 0.0f;   // g accumulated on the scale

    // Replay of a recorded shot: GAGGIMATE_SIM_REPLAY names a file with a line per sample,
    // `ms,temperature,pressure,flow[,weight]`. While the brew valve is open the boiler temperature, the pressure and the
    // pump flow come from it, by the time since the valve opened, in place of the model's. When the lines have a
    // weight, the simulated Bluetooth scale (sim/main.cpp) is switched on and shows it.
    struct ReplaySample {
        uint32_t ms;
        float temperature, pressure, flow, weight;
    };
    std::vector<ReplaySample> replay;
    bool replayWeighs = false;
    bool replayStarted = false; // a brew has been replayed, or is
    bool replaying = false;     // the brew valve is open
    uint32_t replayStartMs = 0;
    void loadReplay(const char *path);
    void applyReplay(uint32_t now);
};
