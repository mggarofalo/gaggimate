#ifndef BOILERFAULTOVERLAY_H
#define BOILERFAULTOVERLAY_H

#include <cstdint>
#include <functional>

// The touch screen's panel for a boiler fault (openspec/specs/uncommanded-heat): the controller's thermal trip, or the
// display finding the boiler heating with the heater commanded off. It covers the screen with what happened, what to
// do and the boiler temperature, and for the display's own finding it holds the button that acknowledges it. Built in
// code on LVGL's top layer, so no generated EEZ screen changes. Call from the UI task only.
namespace boiler_fault_overlay {

struct View {
    const char *title = nullptr; // null: no fault, no panel
    const char *detail = "";
    bool hasTemperature = false;
    float temperature = 0.0f;     // as displayed
    bool acknowledgeable = false; // the fault is one the owner acknowledges here (the display's own finding)
    bool canAcknowledge = false;  // and it can be acknowledged now
    uint32_t waitSeconds = 0;     // how long until it can be, once the boiler is at rest; 0 before that
    bool unread = false;          // it can be, but only because the display has no reading of the boiler to check
};

// Shows, updates or removes the panel. `acknowledge` is called when the owner has tapped the button and confirmed.
void update(const View &view, const std::function<void()> &acknowledge);

// Whether the panel is up.
bool shown();

} // namespace boiler_fault_overlay

#endif // BOILERFAULTOVERLAY_H
