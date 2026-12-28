#ifndef OVERTEMPERATURELATCH_H
#define OVERTEMPERATURELATCH_H

#include "TemperatureSensor.h"

// The over-temperature trip of a temperature sensor. No Arduino types: test/test_over_temperature_latch covers it.
//
// Trips when a temperature above MAX_SAFE_TEMP is observed, and stays tripped whatever is observed afterwards;
// only a restart clears it. A temperature equal to the limit does not trip it, and neither does NaN (no
// comparison with NaN is true).
class OverTemperatureLatch {
  public:
    // Feed the latest temperature. Returns whether the latch is tripped.
    bool observe(float temperature) {
        tripped = tripped || temperature > MAX_SAFE_TEMP;
        return tripped;
    }

    bool isTripped() const { return tripped; }

  private:
    bool tripped = false;
};

#endif // OVERTEMPERATURELATCH_H
