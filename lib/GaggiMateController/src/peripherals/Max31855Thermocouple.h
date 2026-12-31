#ifndef MAX31855THERMOCOUPLE_H
#define MAX31855THERMOCOUPLE_H

#include "RepeatInterval.h"
#include "TaskStack.h"
#include "TemperatureSensor.h"
#include "ThermocoupleReadings.h"
#include <MAX31855.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

constexpr int MAX31855_UPDATE_INTERVAL = 250;

using temperature_callback_t = std::function<void(float)>;
using temperature_error_callback_t = std::function<void()>;

class Max31855Thermocouple : public TemperatureSensor {
  public:
    Max31855Thermocouple(int csPin, int misoPin, int sckPin, const temperature_callback_t &callback,
                         const temperature_error_callback_t &error_callback);
    float read() override;
    bool isErrorState() override;
    SensorDiagnostics diagnostics() const override { return readings.diagnostics(); }
    size_t taskStackMinFree() const override { return ::taskStackMinFree(taskHandle); }

    void setup() override;
    void loop();

  private:
    MAX31855 *max31855;
    xTaskHandle taskHandle;

    ThermocoupleReadings readings;
    RepeatInterval sensorFailedLog{FAULT_LOG_INTERVAL_MS};
    RepeatInterval overTemperatureLog{FAULT_LOG_INTERVAL_MS};

    int csPin = 0;
    int misoPin = 0;
    int sckPin = 0;

    temperature_callback_t callback;
    temperature_error_callback_t error_callback;

    const char *LOG_TAG = "Max31855Thermocouple";
    static void monitorTask(void *arg);
};

#endif // MAX31855THERMOCOUPLE_H
