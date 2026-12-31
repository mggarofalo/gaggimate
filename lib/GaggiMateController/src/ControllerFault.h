#ifndef CONTROLLERFAULT_H
#define CONTROLLERFAULT_H

#include <GaggiMateComm.h>

// Fork: the controller's error state and the only three ways it changes. No Arduino types:
// test/test_controller_fault covers it.
//
// The state is one of ERROR_CODE_NONE, ERROR_CODE_TIMEOUT (the display stopped talking; a message from it ends
// this) and ERROR_CODE_RUNAWAY (a thermal fault; nothing ends this but a restart). It reads as its error code, so
// it compares with the ERROR_CODE_ constants and passes to sendError; it cannot be assigned.
class ControllerFault {
  public:
    int code() const { return state; }
    operator int() const { return code(); }

    // A message from the display arrived. Ends a timeout and leaves a thermal fault alone.
    void pingReceived() {
        if (state == ERROR_CODE_TIMEOUT)
            state = ERROR_CODE_NONE;
    }

    // The display has been silent for too long. Returns whether this call took the state from healthy to timed
    // out; false when it already was, or when a thermal fault holds.
    bool pingTimedOut() {
        if (state != ERROR_CODE_NONE)
            return false;
        state = ERROR_CODE_TIMEOUT;
        return true;
    }

    // A thermal fault. Returns whether this call was the first to raise it.
    bool thermalFault() {
        if (state == ERROR_CODE_RUNAWAY)
            return false;
        state = ERROR_CODE_RUNAWAY;
        return true;
    }

  private:
    int state = ERROR_CODE_NONE;
};

#endif // CONTROLLERFAULT_H
