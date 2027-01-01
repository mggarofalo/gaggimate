#ifndef STANDBY_AFTER_REFILL_H
#define STANDBY_AFTER_REFILL_H

#include "constants.h"

// Standby that waits for the boiler refill after steaming (openspec/specs/boiler-refill/spec.md).
namespace standby_after_refill {

// Whether a request for standby has to leave steam mode first, so that the refill that follows steam runs. Only where
// such a refill exists: a single boiler, with the Boiler Refill plugin on and a time above 0.
constexpr bool leavesSteamFirst(int mode, bool refillsAfterSteam) { return mode == MODE_STEAM && refillsAfterSteam; }

// Remembers that standby was asked for while a refill ran.
class Latch {
  public:
    // Standby was asked for. True: go to standby now. False: a refill runs; standby follows when due() says so.
    bool request(bool refillRunning) {
        waiting = refillRunning;
        return !waiting;
    }
    // Something else changed the mode: the wish is dropped.
    void cancel() { waiting = false; }
    // True once, when the refill that was waited for has ended, however it ended.
    bool due(bool refillRunning) {
        if (!waiting || refillRunning)
            return false;
        waiting = false;
        return true;
    }
    bool isWaiting() const { return waiting; }

  private:
    bool waiting = false;
};

} // namespace standby_after_refill

#endif // STANDBY_AFTER_REFILL_H
