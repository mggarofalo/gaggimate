#ifndef RADIALSHOTVIEW_H
#define RADIALSHOTVIEW_H

#include "RadialShotModel.h"

class Controller;

// The shot view (openspec/specs/shot-view/spec.md): outside progress mode, on a 480×480 display, the status screen
// shows a shot as the dial (an open ring with a time band, a pressure band and a flow band) or the glance view (the
// time band and large numbers), in place of the Cartesian chart and the ring gauges. A swipe left or right switches
// between the two. The shot is in RadialShotModel.h and the picture in RadialShotPaint.h; this is the LVGL part.
// Built in code as a child of the generated status screen, so no generated EEZ file changes and another screen (an
// error's standby screen) cannot be covered by it. Call from the UI task only.
namespace radial_shot_view {

// Once per render pass, after the screen change has been handled. `chartMode` is the flag the generated status
// screen shows its chart for: the setting is not progress, there is a pressure sensor, and the profile is a shot's.
void update(Controller &controller, bool chartMode);

// What the view is doing, for the simulator's test.
struct State {
    bool built = false;          // the buffer and the view's objects exist
    bool shown = false;          // the view is on the display
    bool glance = false;         // it is the glance view
    bool dialsHidden = false;    // the generated ring gauges are hidden
    bool contentsHidden = false; // the generated progress and chart views are hidden
    bool running = false;        // the shot it holds has not ended
    bool checkShown = false;     // the stop control shows the check
    bool cup = false;            // the centre is the weight's cup
    int fillRow = 0;             // the first row the weight has filled
    int samples = 0;
    unsigned long elapsedMs = 0; // the shot's clock
    unsigned long spanMs = 0;    // the ring's span
    int top = 0;                 // the value scale's top
    int controlX = 0;            // the centre of the stop control on the screen
    int controlY = 0;
    radial_shot::Readout text; // what the labels show
};
State state();

} // namespace radial_shot_view

#endif // RADIALSHOTVIEW_H
