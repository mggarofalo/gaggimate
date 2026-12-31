#ifndef REPEATINTERVAL_H
#define REPEATINTERVAL_H

#include <cstdint>

// Fork: limits how often something repeats, for a log line about a state that holds for good. No Arduino types:
// test/test_repeat_interval covers it.

// How often the controller repeats a log line about a fault that holds until restart. The first line is printed
// when the fault appears; the repeats are for someone who opens the serial port afterwards.
constexpr uint32_t FAULT_LOG_INTERVAL_MS = 30000;

// due() is true the first time it is asked and then once every `intervalMs`. Times are millis() values; they
// wrap, and differences stay right.
class RepeatInterval {
  public:
    explicit constexpr RepeatInterval(uint32_t intervalMs) : intervalMs(intervalMs) {}

    bool due(uint32_t nowMs) {
        if (started && nowMs - lastMs < intervalMs)
            return false;
        started = true;
        lastMs = nowMs;
        return true;
    }

  private:
    uint32_t intervalMs;
    uint32_t lastMs = 0;
    bool started = false;
};

#endif // REPEATINTERVAL_H
