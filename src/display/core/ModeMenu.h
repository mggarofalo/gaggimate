#ifndef MODEMENU_H
#define MODEMENU_H

// The modes the touch screen offers and their order: the menu's icons, and what a left or right swipe on a mode
// screen leads to (openspec/specs/mode-swipe). No Arduino types, so `pio test -e native -f test_mode_menu` covers it.

#include "constants.h"

namespace mode_menu {

constexpr int MAX_MODES = 4;

struct Modes {
    int mode[MAX_MODES];
    int count;
};

// Brew and steam always; water unless the machine has two boilers; grind when a grinder is configured. The generated
// menu screen hides its Water and Grind icons by the same two rules.
constexpr Modes offered(bool dualBoiler, bool grindAvailable) {
    Modes modes{{MODE_BREW, MODE_STEAM, 0, 0}, 2};
    if (!dualBoiler)
        modes.mode[modes.count++] = MODE_WATER;
    if (grindAvailable)
        modes.mode[modes.count++] = MODE_GRIND;
    return modes;
}

} // namespace mode_menu

#endif // MODEMENU_H
