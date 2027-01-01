#ifndef MODEMENU_H
#define MODEMENU_H

// The modes the touch screen offers: the menu's icons, and the pages a left or right swipe on a mode screen moves
// between (openspec/specs/mode-swipe). No Arduino types, so `pio test -e native -f test_mode_menu` covers it.

#include "constants.h"

namespace mode_menu {

constexpr int MAX_MODES = 4;

struct Modes {
    int mode[MAX_MODES];
    int count;
};

// The offered modes as pages from left to right: grind when a grinder is configured, water unless the machine has two
// boilers, brew, steam. The generated menu screen hides its Water and Grind icons by the same two rules.
constexpr Modes offered(bool dualBoiler, bool grindAvailable) {
    Modes modes{{0, 0, 0, 0}, 0};
    if (grindAvailable)
        modes.mode[modes.count++] = MODE_GRIND;
    if (!dualBoiler)
        modes.mode[modes.count++] = MODE_WATER;
    modes.mode[modes.count++] = MODE_BREW;
    modes.mode[modes.count++] = MODE_STEAM;
    return modes;
}

// The mode a swipe leads to from `shown`, the mode of the page on the display: the page to the right for step +1 (a
// swipe left), the page to the left for -1 (a swipe right). At an end it is `shown` itself: the pages do not wrap.
// From a mode that is not offered, such as grind after the grinder was turned off, either step leads to brew.
constexpr int afterSwipe(const Modes &modes, int shown, int step) {
    for (int i = 0; i < modes.count; i++) {
        if (modes.mode[i] == shown) {
            const int target = i + (step > 0 ? 1 : -1);
            return target < 0 || target >= modes.count ? shown : modes.mode[target];
        }
    }
    return MODE_BREW;
}

// Whether opening the menu also ends the running process and puts the machine in brew mode, as upstream always does
// (openspec/specs/menu-open). Only while something runs, or from the status (shot) or standby screen; from an idle
// page the menu is only shown and the mode stays.
constexpr bool menuOpenResets(bool fromShotOrStandby, bool active) { return fromShotOrStandby || active; }

} // namespace mode_menu

#endif // MODEMENU_H
