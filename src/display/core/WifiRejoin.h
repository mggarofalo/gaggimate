#ifndef WIFIREJOIN_H
#define WIFIREJOIN_H

#include <cstdint>

// When a display that fell back to its setup access point tries the home network again.
// The display waits about 10 s for an address at boot. A slow DHCP answer or a router that is still
// restarting misses that window, and without this the display stays in setup mode until it is restarted.
// Spec: openspec/specs/wifi-rejoin. No Arduino types, so it is unit-tested on the host (test/test_wifi_rejoin).
namespace wifi_rejoin {

// As WifiStaWatchdogPlugin's interval. Long enough for DHCP to answer within one attempt, and an attempt
// takes the radio off the access point's channel for a few seconds, so not shorter.
constexpr uint32_t RETRY_INTERVAL_MS = 30000;

class Rejoin {
  public:
    // The join window at boot ended without an address although credentials are stored.
    void arm(uint32_t now) {
        armed_ = true;
        lastAttempt = now;
    }

    // The station has an address: the display leaves setup mode and this has nothing more to do.
    void disarm() { armed_ = false; }

    bool armed() const { return armed_; }

    // True when an attempt should start now; the attempt is then counted as started at `now`.
    // apHasClient: someone is associated with the setup access point, so is using setup. An attempt would
    // stall their connection and fail the wizard's network scan. updating: a firmware update is running.
    // The subtraction keeps the interval right when millis() wraps.
    bool attemptDue(uint32_t now, bool apHasClient, bool updating) {
        if (!armed_ || apHasClient || updating)
            return false;
        if (now - lastAttempt < RETRY_INTERVAL_MS)
            return false;
        lastAttempt = now;
        return true;
    }

  private:
    bool armed_ = false;
    uint32_t lastAttempt = 0;
};

} // namespace wifi_rejoin

#endif // WIFIREJOIN_H
