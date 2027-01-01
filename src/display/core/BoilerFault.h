#ifndef BOILERFAULT_H
#define BOILERFAULT_H

// What the display says about a boiler fault: a title for the standby screen's label and the web UI's status line.
// One place, so every surface says the same. No Arduino types, so it can be tested on the host.
namespace boiler_fault {

struct Text {
    const char *title;
    const char *detail;
};

// The controller's thermal error (error 4).
inline Text trip() { return {"Temperature error, restart...", ""}; }

// The fault the display shows, if any.
struct Fault {
    bool present = false;
    Text text{"", ""};
};

// Of the controller's errors only the thermal one (`thermalError`) has words of its own.
inline Fault describe(bool thermalError) {
    if (thermalError)
        return {true, trip()};
    return {};
}

} // namespace boiler_fault

#endif // BOILERFAULT_H
