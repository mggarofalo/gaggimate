#ifndef REFILLPROCESS_H
#define REFILLPROCESS_H

#include <display/core/RefillTime.h>
#include <display/core/process/PumpProcess.h>

// The Boiler Refill plugin's pump run: the same run as hot water, told apart so that the display can name it and
// standby can wait for it (openspec/specs/boiler-refill/spec.md).
class RefillProcess : public PumpProcess {
  public:
    explicit RefillProcess(int duration) : PumpProcess(refill_time::clamp(duration)) {}

    bool isRefill() override { return true; }
};

#endif // REFILLPROCESS_H
