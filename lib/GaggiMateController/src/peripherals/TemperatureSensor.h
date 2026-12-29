#ifndef TEMPERATURESENSOR_H
#define TEMPERATURESENSOR_H

#include "BoilerDiagnostics.h"

constexpr double MAX_SAFE_TEMP = 170.0;

class TemperatureSensor {
  public:
    virtual ~TemperatureSensor() = default;
    virtual float read();
    virtual bool isErrorState();
    virtual void setup();
    // What the sensor knows beyond its temperature; nothing unless the sensor type overrides this.
    virtual SensorDiagnostics diagnostics() const { return {}; }
};

#endif // TEMPERATURESENSOR_H
