#ifndef HOMECONTROLSMODEL_H
#define HOMECONTROLSMODEL_H

// The side buttons and page icons on the mode pages (openspec/specs/home-controls): which is shown and live in which
// state, and where the page icons sit on the round 480 x 480 glass. No LVGL or Arduino types, so
// `pio test -e native -f test_home_controls` covers it. The side buttons are widgets of the design project
// (home_controls in scripts/eez/fork_edits.py, which also says where they sit); DefaultUI gives them flags() of this.
// HomeControls.cpp draws the page icons.

#include <display/core/ModeMenu.h>
#include <display/core/constants.h>

namespace home_controls {

constexpr int CENTRE = 240;        // of the glass, both axes
constexpr int PAGE_ICONS_Y = 68;   // the middle of the row of page icons, between the readouts and the title
constexpr int PAGE_ICON_PITCH = 40; // between icon centres
// The two sizes the page icons are drawn at. scripts/svg_icons.py reads them here: run it after changing one.
constexpr int PAGE_ICON_SIZE = 24;       // a page that is not the one shown
constexpr int PAGE_ICON_SIZE_SHOWN = 30; // the shown page's: 25 % larger

enum class Control { Profile, Adjust, Standby, Flush };
constexpr int CONTROL_COUNT = 4;

// What the display shows, as far as the controls care.
struct State {
    int page;              // MODE_* of the mode page on the display, MODE_STANDBY for any other screen
    bool adjusting;        // the brew page shows its adjust view
    bool confirming;       // the brew page asks for confirmation of a warning, or shows the flush caution
    bool active;           // a process runs
    bool flushRecommended; // "Flush recommended" is among the warnings
};

enum class Look {
    Hidden,
    Normal,
    Amber, // live, drawn in the warning colour
    Off,   // drawn dim, ignores taps
};

constexpr bool isLive(Look look) { return look == Look::Normal || look == Look::Amber; }

constexpr bool showsControls(const State &state) {
    return (state.page == MODE_BREW || state.page == MODE_STEAM || state.page == MODE_WATER || state.page == MODE_GRIND) &&
           !state.adjusting && !state.confirming;
}

// Standby is on every page and live even while something runs: it is the way to stop everything. The other three
// belong to the brew page and wait for a process to end.
constexpr Look look(Control control, const State &state) {
    if (!showsControls(state))
        return Look::Hidden;
    if (control == Control::Standby)
        return Look::Normal;
    if (state.page != MODE_BREW)
        return Look::Hidden;
    if (state.active)
        return Look::Off;
    return control == Control::Flush && state.flushRecommended ? Look::Amber : Look::Normal;
}

// What the generated side buttons are told (ui_flags.home_controls, home_controls_waiting and flush_amber). The
// project puts standby on every mode page and the other three on the brew page, and gives those three the waiting
// look: its table in scripts/eez/fork_edits.py and look() above must agree on which they are.
struct Flags {
    bool shown;      // the controls show
    bool waiting;    // a process runs: every control but standby is off
    bool flushAmber; // Flush is live and drawn in the warning colour
};

constexpr Flags flags(const State &state) {
    return {showsControls(state), state.active, look(Control::Flush, state) == Look::Amber};
}

// One icon per page a swipe offers, in page order. `shown` is the index of the shown page's, or -1 on a page no
// longer offered. Dim while a swipe would be ignored (ModeSwipe.cpp).
struct PageIcons {
    mode_menu::Modes pages; // count 0: no icon
    int shown;
    bool dim;
};

constexpr PageIcons pageIcons(const mode_menu::Modes &pages, const State &state) {
    if (!showsControls(state))
        return {{{0, 0, 0, 0}, 0}, -1, false};
    int shown = -1;
    for (int i = 0; i < pages.count; i++) {
        if (pages.mode[i] == state.page)
            shown = i;
    }
    return {pages, shown, state.active};
}

constexpr bool operator==(const PageIcons &a, const PageIcons &b) {
    if (a.pages.count != b.pages.count || a.shown != b.shown || a.dim != b.dim)
        return false;
    for (int i = 0; i < a.pages.count; i++) {
        if (a.pages.mode[i] != b.pages.mode[i])
            return false;
    }
    return true;
}

struct Point {
    int x;
    int y;
};

constexpr Point pageIconCentre(int index, int count) {
    return {CENTRE - (count - 1) * PAGE_ICON_PITCH / 2 + index * PAGE_ICON_PITCH, PAGE_ICONS_Y};
}

// What a page icon looks like: its size, and how much of the text colour it has over the background, of 255. The
// shown page's is the text colour itself; the others are grey. Dimmed, both are darker and the shown one still leads.
constexpr int pageIconSize(bool shown) { return shown ? PAGE_ICON_SIZE_SHOWN : PAGE_ICON_SIZE; }
constexpr int pageIconShare(bool shown, bool dim) { return shown ? (dim ? 140 : 255) : (dim ? 45 : 100); }

} // namespace home_controls

#endif // HOMECONTROLSMODEL_H
