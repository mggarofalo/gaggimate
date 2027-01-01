#ifndef RADIALSHOTVIEW_H
#define RADIALSHOTVIEW_H

class Controller;

// The radial shot view (openspec/specs/shot-view/spec.md): in chart mode on a 480×480 display the status screen shows
// a running shot as a stopwatch dial in place of the Cartesian chart and the ring gauges. The picture's rules are in
// RadialShotModel.h; this is the LVGL part. Built in code as a child of the generated status screen, so no generated
// EEZ file changes and another screen (an error's standby screen) cannot be covered by it. Call from the UI task only.
namespace radial_shot_view {

// Once per render pass, after the screen change has been handled. `chartMode` is the flag the generated status
// screen shows its chart for.
void update(Controller &controller, bool chartMode);

// What the view is doing, for the simulator's test.
struct State {
    bool built = false;          // the buffer and the view's objects exist
    bool shown = false;          // the view is on the display
    bool dialsHidden = false;    // the generated ring gauges are hidden
    bool contentsHidden = false; // the generated progress and chart views are hidden
    bool running = false;        // the shot it holds has not ended
    bool stopIsPause = false;    // the control shows the pause image
    int samples = 0;
    unsigned long periodMs = 0;
    int controlX = 0; // the centre of the stop control on the screen
    int controlY = 0;
};
State state();

} // namespace radial_shot_view

#endif // RADIALSHOTVIEW_H
