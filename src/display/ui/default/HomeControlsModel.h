#ifndef HOMECONTROLSMODEL_H
#define HOMECONTROLSMODEL_H

// The side buttons and page icons on the mode pages (openspec/specs/home-controls): which control is shown and live
// in which state. No LVGL or Arduino types, so `pio test -e native -f test_home_controls` covers it. The buttons
// and the icons are widgets of the design project (home_controls and page_icons in scripts/eez/fork_edits.py, which
// say where they sit and what they look like); DefaultUI gives them flags() of this.

#include <display/core/constants.h>

namespace home_controls {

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

// What the generated controls are told (ui_flags.home_controls, home_controls_waiting and flush_amber). The project
// puts standby on every mode page and the other three on the brew page, and gives those three the waiting look: its
// table in scripts/eez/fork_edits.py and look() above must agree on which they are. The page icons show with the
// controls and are dimmed while waiting.
struct Flags {
    bool shown;      // the controls and the page icons show
    bool waiting;    // a process runs: every control but standby is off, and the page icons are dimmed
    bool flushAmber; // Flush is live and drawn in the warning colour
};

constexpr Flags flags(const State &state) {
    return {showsControls(state), state.active, look(Control::Flush, state) == Look::Amber};
}

} // namespace home_controls

#endif // HOMECONTROLSMODEL_H
