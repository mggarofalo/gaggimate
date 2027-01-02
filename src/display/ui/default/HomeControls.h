#ifndef HOMECONTROLS_H
#define HOMECONTROLS_H

#include "HomeControlsModel.h"

// The page icons above each mode page's title (openspec/specs/home-controls), one per page a swipe offers.
// HomeControlsModel.h says where each sits and what it looks like; this draws them, as the last child of the page's
// generated screen, so they go when the screen does. The side buttons are widgets of the design project. Call from
// the UI task only.
namespace home_controls {

// Brings the page icons in line with `state`: builds them when the page's screen is new. Call once per UI pass,
// after a screen change.
void update(const State &state, const mode_menu::Modes &pages);

// What is on the glass now, for the simulator's console.
struct Snapshot {
    bool built;           // the icons exist on the screen that is up
    PageIcons pageIcons;  // as drawn; no pages when none
    bool pageIconsClear;  // no label or image of the page lies under the row of page icons
};
Snapshot snapshot();

} // namespace home_controls

#endif // HOMECONTROLS_H
