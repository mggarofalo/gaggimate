#ifndef AUTOTUNESTART_H
#define AUTOTUNESTART_H

#include <cstdint>

// Whether the display starts a PID autotune when asked (openspec/specs/autotune-start-check). No Arduino types, so
// it is unit-tested on the host (test/test_autotune_start).
namespace autotune_start {

// What the display did with a request to start.
enum class StartResult : uint8_t {
    Started,
    Busy, // a process is active or the machine is not ready
};

} // namespace autotune_start

#endif // AUTOTUNESTART_H
