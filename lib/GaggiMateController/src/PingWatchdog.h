#ifndef PINGWATCHDOG_H
#define PINGWATCHDOG_H

#include <cstdint>

// Fork: when the display has been silent for too long. No Arduino types: test/test_ping_watchdog covers it.
//
// Times are millis() values. They wrap after 49.7 days, and the unsigned difference stays right across the wrap.
// `nowMs` must be read from the clock after `lastPingMs` was read from where the ping handler stores it: a ping
// that lands between the two reads is then newer than `lastPingMs` and older than `nowMs`, never "in the future".
// (Comparing the two times instead, to rule that case out, is what stopped the watchdog after a wrap.)
//
// Overdue means more than `timeoutSeconds` whole seconds of silence, as the controller has always counted it:
// with 20 s, from 21,000 ms on.
inline bool pingOverdue(uint32_t nowMs, uint32_t lastPingMs, double timeoutSeconds) {
    return static_cast<uint32_t>(nowMs - lastPingMs) / 1000 > timeoutSeconds;
}

#endif // PINGWATCHDOG_H
