#ifndef CONTROLLERFAULT_H
#define CONTROLLERFAULT_H

#include <GaggiMateComm.h>
#include <atomic>

// Fork: the controller's error state and the only three ways it changes. No Arduino types:
// test/test_controller_fault covers it.
//
// The state is one of ERROR_CODE_NONE, ERROR_CODE_TIMEOUT (the display stopped talking; a message from it ends
// this) and ERROR_CODE_RUNAWAY (a thermal fault; nothing ends this but a restart). It reads as its error code, so
// it compares with the ERROR_CODE_ constants and passes to sendError; it cannot be assigned.
//
// Three tasks call these (the dispatch task, the main loop, and the thermocouple or heater task), so each
// transition is one atomic step. Testing the state and then assigning it let a ping, or a ping timeout, that had
// read the state just before a thermal fault write over the fault just after it.
class ControllerFault {
  public:
    int code() const { return state.load(); }
    operator int() const { return code(); }

    // A message from the display arrived. Ends a timeout and leaves a thermal fault alone.
    void pingReceived() {
        int expected = ERROR_CODE_TIMEOUT;
        state.compare_exchange_strong(expected, ERROR_CODE_NONE);
    }

    // The display has been silent for too long. Returns whether this call took the state from healthy to timed
    // out; false when it already was, or when a thermal fault holds.
    bool pingTimedOut() {
        int expected = ERROR_CODE_NONE;
        return state.compare_exchange_strong(expected, ERROR_CODE_TIMEOUT);
    }

    // A thermal fault. Returns whether this call was the first to raise it.
    bool thermalFault() { return state.exchange(ERROR_CODE_RUNAWAY) != ERROR_CODE_RUNAWAY; }

  private:
    std::atomic<int> state{ERROR_CODE_NONE};
};

#endif // CONTROLLERFAULT_H
