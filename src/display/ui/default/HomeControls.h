#ifndef HOMECONTROLS_H
#define HOMECONTROLS_H

#include "HomeControlsModel.h"

// The side buttons and page icons on the mode pages (openspec/specs/home-controls): standby on every page, profile and
// adjust above it on the brew page, and one icon per page above the title. HomeControlsModel.h says where each sits,
// which is live and what it looks like; this draws it. Built in code as the last child of the page's generated
// screen, so no generated EEZ file changes and the controls go when the screen does. Call from the UI task only.
namespace home_controls {

// Brings the controls in line with `state`: builds them when the page's screen is new, and hides the brew page's two
// generated icons that the profile and adjust buttons replace. Call once per UI pass, after a screen change.
void update(const State &state, const mode_menu::Modes &pages);

// What is on the glass now, for the simulator's console.
struct Snapshot {
    bool built;                 // the controls exist on the screen that is up
    bool shown[CONTROL_COUNT];  // a button exists and is not hidden
    bool live[CONTROL_COUNT];   // and takes taps
    bool amber[CONTROL_COUNT];  // and is drawn in the warning colour
    PageIcons pageIcons;        // as drawn; no pages when none
    bool pageIconsClear;        // no label or image of the page lies under the row of page icons
    bool generatedIconsHidden;  // the brew page's two icons beside the profile's name
};
Snapshot snapshot();

} // namespace home_controls

#endif // HOMECONTROLS_H
