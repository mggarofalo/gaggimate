#ifndef HOMECONTROLSMODEL_H
#define HOMECONTROLSMODEL_H

// The side buttons and page dots on the mode pages (openspec/specs/home-controls): where each sits on the round
// 480 x 480 glass, and which is shown and live in which state. No LVGL or Arduino types, so
// `pio test -e native -f test_home_controls` covers it. HomeControls.cpp draws what this says.

#include <display/core/ModeMenu.h>
#include <display/core/constants.h>

namespace home_controls {

constexpr int CENTRE = 240;        // of the glass, both axes
constexpr int TICKS_INNER = 206;   // inner edge of the generated ring of dial ticks, from the centre (measured)
constexpr int RAIL_RADIUS = 158;   // centre of each side button, from the centre of the glass
constexpr int RAIL_STEP_DEG = 36;  // between neighbouring side buttons
constexpr int BUTTON_RADIUS = 30;  // as drawn
constexpr int TARGET_RADIUS = 32;  // as touched
constexpr int DOTS_Y = 127;        // page dots, under the title
constexpr int DOT_PITCH = 16;      // between dot centres
constexpr int DOT_RADIUS = 3;      // 4 when lit
constexpr int CAPTION_GAP = 14;     // from a button's lower edge to the middle of its caption
constexpr int START_X = 240;       // the generated start control, which the stack must keep clear of
constexpr int START_Y = 372;

enum class Control { Profile, Adjust, Standby, Flush };
constexpr int CONTROL_COUNT = 4;

struct Point {
    int x;
    int y;
};

// Centres on the rail: profile one step above 3 o'clock, adjust at 3 o'clock, standby one step below, flush at
// 9 o'clock. RAIL_RADIUS x (cos, sin) of the step, rounded; the test recomputes them.
constexpr Point centre(Control control) {
    switch (control) {
    case Control::Profile:
        return {368, 147};
    case Control::Adjust:
        return {398, 240};
    case Control::Standby:
        return {368, 333};
    default:
        return {82, 240};
    }
}

// The middle of the caption under a button (Flush has one: its glyph is also the warning's).
constexpr Point captionCentre(Control control) { return {centre(control).x, centre(control).y + BUTTON_RADIUS + CAPTION_GAP}; }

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

// One dot per page a swipe offers, in page order. `lit` is the shown page's, or -1 on a page no longer offered.
// Dim while a swipe would be ignored (ModeSwipe.cpp).
struct Dots {
    int count; // 0: none shown
    int lit;
    bool dim;
};

constexpr Dots dots(const mode_menu::Modes &pages, const State &state) {
    if (!showsControls(state))
        return {0, -1, false};
    int lit = -1;
    for (int i = 0; i < pages.count; i++) {
        if (pages.mode[i] == state.page)
            lit = i;
    }
    return {pages.count, lit, state.active};
}

constexpr Point dotCentre(int index, int count) { return {CENTRE - (count - 1) * DOT_PITCH / 2 + index * DOT_PITCH, DOTS_Y}; }

// What a dot looks like: its radius, and how much of the text colour it has over the background, of 255.
constexpr int dotRadius(bool lit) { return lit ? DOT_RADIUS + 1 : DOT_RADIUS; }
constexpr int dotShare(bool lit, bool dim) { return lit ? (dim ? 140 : 255) : (dim ? 45 : 90); }

} // namespace home_controls

#endif // HOMECONTROLSMODEL_H
