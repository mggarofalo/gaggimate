#ifndef IMAGE_CONFIRMATION_H
#define IMAGE_CONFIRMATION_H

#include <atomic>
#include <cstdint>

// Fork (spec image-rollback): when a firmware image that booted for the first time after an update may be confirmed.
// The bootloader replaces an image that is never confirmed with the previous one at the next reset.
//
// Everything here only looks at what the firmware did anyway; nothing here starts, stops, delays or changes
// anything. No Arduino or ESP-IDF types: test/test_image_confirmation covers it.
//
// Times are millis() values and every comparison is an unsigned difference, so it holds across the wrap.
namespace image_rollback {

// Values match gaggimate.ImageState in the protocol.
enum class ImageState : uint8_t {
    Unknown = 0,    // a controller that does not say (stock firmware)
    Confirmed = 1,  // flashed over USB, or an update that confirmed itself
    Pending = 2,    // first boot after an update; replaced by the previous image at the next reset unless confirmed
    RolledBack = 3, // confirmed, and the last update to this board was replaced by this image
};

// As published in res:ota-settings.
inline const char *imageStateKey(ImageState state) {
    switch (state) {
    case ImageState::Confirmed:
        return "confirmed";
    case ImageState::Pending:
        return "pending";
    case ImageState::RolledBack:
        return "rolled-back";
    default:
        return "unknown";
    }
}

// What the protocol field holds; a value this build does not know reads as unknown.
inline ImageState imageStateFromWire(uint32_t value) {
    return value <= static_cast<uint32_t>(ImageState::RolledBack) ? static_cast<ImageState>(value) : ImageState::Unknown;
}

// Whether an update of either board may start on a board whose own image is in `state`. Writing the other slot of
// a pending board would destroy the image it falls back to.
inline bool updateAllowed(ImageState state) { return state != ImageState::Pending; }

// Whether the self-test has passed: the board has been healthy without a break for `holdMs`.
class HealthHold {
  public:
    explicit constexpr HealthHold(uint32_t holdMs) : holdMs(holdMs) {}

    // Takes one look at the board. Returns whether it has now been healthy for the whole hold time. One unhealthy
    // look starts the count again.
    bool observe(bool healthy, uint32_t nowMs) {
        if (!healthy) {
            holding = false;
            return false;
        }
        if (!holding) {
            holding = true;
            since = nowMs;
        }
        return nowMs - since >= holdMs;
    }

    // How long the board has been healthy without a break, for the log; 0 while it is not.
    uint32_t heldFor(uint32_t nowMs) const { return holding ? nowMs - since : 0; }

  private:
    uint32_t holdMs;
    bool holding = false;
    uint32_t since = 0;
};

// ---------------------------------------------------------------------------------------------------------------
// Controller
// ---------------------------------------------------------------------------------------------------------------

// The controller confirms after a session with its display that lasted this long: fifteen pings, and longer than
// one period of the ping watchdog.
constexpr uint32_t CONTROLLER_HOLD_MS = 30000;
// The display pings every 2 s (PING_INTERVAL); three missed pings end the session for this purpose.
constexpr uint32_t DISPLAY_SILENCE_MS = 6000;
// A pending controller image that has not reached its temperature and heater tasks by then is reverted.
constexpr uint32_t CONTROLLER_STARTUP_GUARD_MS = 60000;

// The session with the display, as the self-test sees it: a message from the display has been handled over the
// current link, and the last one is recent. The comms tasks write it and the main loop reads it, so each member is
// atomic.
class DisplaySession {
  public:
    // A message from the display was handled. The time first: with `seen` set and the old time still in place, a
    // reader would take a message from an earlier link for one over this link.
    void message(uint32_t nowMs) {
        lastMessage = nowMs;
        seen = true;
    }
    // The link went down. A session on the next link starts from its own first message, and the next alive() is
    // false whatever arrives in between, so a drop always starts the hold again.
    void linkDown() {
        seen = false;
        dropped = true;
    }

    // `clock()` returns millis(). It is called after the last message's time is read: a message that arrived between
    // reading the clock and reading that time would look 49 days old (PingWatchdog.h has the same rule).
    template <typename Clock> bool alive(Clock &&clock) {
        const bool linkDropped = dropped.exchange(false);
        const bool sawOne = seen.load();
        const uint32_t last = lastMessage.load();
        return !linkDropped && sawOne && static_cast<uint32_t>(clock()) - last <= DISPLAY_SILENCE_MS;
    }

  private:
    std::atomic<bool> seen{false};
    std::atomic<bool> dropped{false};
    std::atomic<uint32_t> lastMessage{0};
};

// Whether the boiler's temperature sensor loop has run: it has a sample (`rawTemperature`, 0 until the first good
// one), has counted a failed read, or publishes a temperature. A sensor type that keeps no diagnostics reports the
// first two as 0 and false, and counts once it reads above 0. A fault counts as much as a reading: the loop ran.
inline bool sensorLoopRan(float rawTemperature, bool readErrors, float temperature) {
    return rawTemperature != 0.0f || readErrors || temperature > 0.0f;
}

enum class ControllerWaiting : uint8_t { Nothing, Sensor, Display };

struct ControllerEvidence {
    bool sensorLoopRan = false;
    bool displaySession = false; // DisplaySession::alive
};

// What a pending controller image is still waiting for, the sensor first.
inline ControllerWaiting controllerWaitingFor(const ControllerEvidence &evidence) {
    if (!evidence.sensorLoopRan)
        return ControllerWaiting::Sensor;
    if (!evidence.displaySession)
        return ControllerWaiting::Display;
    return ControllerWaiting::Nothing;
}

inline const char *controllerWaitingText(ControllerWaiting waiting) {
    switch (waiting) {
    case ControllerWaiting::Sensor:
        return "the temperature sensor";
    case ControllerWaiting::Display:
        return "the display";
    default:
        return "the session to last";
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Display
// ---------------------------------------------------------------------------------------------------------------

constexpr uint32_t DISPLAY_HOLD_MS = 60000;
// A pending display image not confirmed by then reverts itself. Covers the 10 s join window, several 30 s rejoin
// attempts and two update checks even if one sits through the 120 s TLS timeout.
constexpr uint32_t DISPLAY_DEADLINE_MS = 300000;
// How often a pending display image checks for updates; the usual interval is 30 minutes.
constexpr uint32_t PENDING_UPDATE_CHECK_INTERVAL_MS = 30000;
constexpr uint32_t PENDING_LOG_INTERVAL_MS = 10000;

inline uint32_t updateCheckIntervalMs(bool imagePending, uint32_t usualMs) {
    return imagePending ? PENDING_UPDATE_CHECK_INTERVAL_MS : usualMs;
}

// What a pending display image is still waiting for. Also the reason stored when the deadline reverts it, so the
// values are kept in settings storage: append, never renumber.
enum class DisplayWaiting : uint8_t {
    Nothing = 0,
    Startup = 1,     // setup() has not finished
    Tasks = 2,       // the logic task or a UI task is not running
    Wifi = 3,        // the station has no address
    UpdateCheck = 4, // no update check has succeeded since boot
    Controller = 5,  // the controller was connected when the update began and is not now
    Hold = 6,        // everything is there, but has not been for DISPLAY_HOLD_MS yet
};

struct DisplayEvidence {
    bool tasksRunning = false;
    bool wifiHasAddress = false;
    bool updateCheckSucceeded = false;
    bool controllerRequired = false; // the controller was connected when the update that wrote this image began
    bool controllerConnected = false;
};

// The first thing still missing, in the order it has to come; Nothing when the hold may run.
inline DisplayWaiting displayWaitingFor(const DisplayEvidence &evidence) {
    if (!evidence.tasksRunning)
        return DisplayWaiting::Tasks;
    if (!evidence.wifiHasAddress)
        return DisplayWaiting::Wifi;
    if (!evidence.updateCheckSucceeded)
        return DisplayWaiting::UpdateCheck;
    if (evidence.controllerRequired && !evidence.controllerConnected)
        return DisplayWaiting::Controller;
    return DisplayWaiting::Nothing;
}

// A stored reason; a value this build does not know reads as none.
inline DisplayWaiting displayWaitingFromStored(uint8_t value) {
    return value <= static_cast<uint8_t>(DisplayWaiting::Hold) ? static_cast<DisplayWaiting>(value) : DisplayWaiting::Nothing;
}

// As published in displayRevertReason; empty for none.
inline const char *displayWaitingKey(DisplayWaiting waiting) {
    switch (waiting) {
    case DisplayWaiting::Startup:
        return "startup";
    case DisplayWaiting::Tasks:
        return "tasks";
    case DisplayWaiting::Wifi:
        return "wifi";
    case DisplayWaiting::UpdateCheck:
        return "update-check";
    case DisplayWaiting::Controller:
        return "controller";
    case DisplayWaiting::Hold:
        return "hold";
    default:
        return "";
    }
}

// For the serial log: "waiting for <text>" and "not confirmed (<text>)".
inline const char *displayWaitingText(DisplayWaiting waiting) {
    switch (waiting) {
    case DisplayWaiting::Startup:
        return "start-up did not finish";
    case DisplayWaiting::Tasks:
        return "a task is not running";
    case DisplayWaiting::Wifi:
        return "no Wi-Fi address";
    case DisplayWaiting::UpdateCheck:
        return "no update check succeeded";
    case DisplayWaiting::Controller:
        return "no controller";
    case DisplayWaiting::Hold:
        return "not healthy for long enough";
    default:
        return "nothing";
    }
}

} // namespace image_rollback

#endif // IMAGE_CONFIRMATION_H
