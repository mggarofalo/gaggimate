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

// The mode a swipe leads to from `shown`, the mode of the screen on the display: the next one for step +1 (a swipe
// left), the previous one for -1 (a swipe right), wrapping round. From a mode that is not offered, such as grind
// after the grinder was turned off, either step leads to brew.
constexpr int afterSwipe(const Modes &modes, int shown, int step) {
    for (int i = 0; i < modes.count; i++) {
        if (modes.mode[i] == shown)
            return modes.mode[(i + (step > 0 ? 1 : modes.count - 1)) % modes.count];
    }
    return MODE_BREW;
}

} // namespace mode_menu

#endif // MODEMENU_H
