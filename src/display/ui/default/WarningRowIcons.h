#ifndef WARNINGROWICONS_H
#define WARNINGROWICONS_H

#include <display/core/WarningManager.h>
#include <lvgl.h>

// The generated warning row (the icons on the brew page and on the menu) has an icon for each of upstream's warnings
// and none for the fork's. This adds one for each warning in its table, as the last child of each row, so the row's
// own layout places it, and shows it in the colour of the warning's tone (display/core/WarningPolicy.h): a reminder
// in the text colour, never a fault's. The images are made by scripts/svg_icons.py (warning_icons.{c,h}) at the size
// of the row's own icons.
namespace warning_row_icons {

// Builds what is missing on the screens that exist, and shows or hides each icon. Every pass of the UI loop, after
// the warnings were evaluated.
void update(const WarningManager &warnings);

// For the simulator's console: the icon of `type` in the row on `screen`.
struct State {
    bool built;   // the screen has the row and the icon is in it
    bool shown;   // and not hidden
    uint32_t rgb; // the colour it is drawn in
};
State state(WarningType type, const lv_obj_t *screen);

} // namespace warning_row_icons

#endif // WARNINGROWICONS_H
