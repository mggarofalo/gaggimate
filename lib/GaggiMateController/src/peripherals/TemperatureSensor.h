#ifndef TEMPERATURESENSOR_H
#define TEMPERATURESENSOR_H

#include "BoilerDiagnostics.h"
#include <cstddef>

constexpr double MAX_SAFE_TEMP = 170.0;

class TemperatureSensor {
  public:
    virtual ~TemperatureSensor() = default;
    virtual float read();
    virtual bool isErrorState();
    virtual void setup();
    // What the sensor knows beyond its temperature; nothing unless the sensor type overrides this.
    virtual SensorDiagnostics diagnostics() const { return {}; }
    // Least stack the sensor's task has had free, in bytes; 0 unless the sensor type reports it.
    virtual size_t taskStackMinFree() const { return 0; }
};

#endif // TEMPERATURESENSOR_H
