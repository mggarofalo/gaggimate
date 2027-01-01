#ifndef REFILL_TIME_H
#define REFILL_TIME_H

// How long a boiler refill may run (openspec/specs/boiler-refill/spec.md). The web UI stores whatever is typed for
// the Boiler Refill plugin's two times, and the pump runs for that long with nothing on the touch screen to stop it.
namespace refill_time {

constexpr int MAX_REFILL_MS = 30000;

// The configured time held to 0..MAX_REFILL_MS. A negative time runs nothing: as an unsigned duration it was 49 days.
constexpr int clamp(int configuredMs) {
    return configuredMs < 0 ? 0 : configuredMs > MAX_REFILL_MS ? MAX_REFILL_MS : configuredMs;
}

} // namespace refill_time

#endif // REFILL_TIME_H
