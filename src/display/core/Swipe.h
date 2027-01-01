#ifndef SWIPE_H
#define SWIPE_H

// What a drag on the touch screen is, from where the finger landed to where it is now (openspec/specs/mode-swipe).
// No Arduino or LVGL types, so the host tests cover it: test/test_swipe.

namespace swipe {

// A drag is judged when the finger is first this far from where it landed, sideways or up and down. 60 px is 6.6 mm
// of the 53 mm glass: a slip stays well under it, a meant swipe goes well past.
constexpr int DISTANCE_PX = 60;

// A drag has a direction when it went at least this many times as far along one axis as along the other: within
// about 27 degrees of level or of upright. LVGL, which still finds the swipe up for the menu, takes the larger axis,
// so a drag between the two rules changes no page.
constexpr int AXIS_RATIO = 2;

enum class Verdict {
    Pending, // not far enough yet
    Left,
    Right,
    Up,
    Down,
    Diagonal,
};

// `dx` and `dy` are the finger's displacement from where it landed, in pixels, y downwards. The first verdict that is
// not Pending is the drag's for good: whoever asks stops asking then (touch_guard::Press does).
constexpr Verdict judge(int dx, int dy) {
    const int sideways = dx < 0 ? -dx : dx;
    const int upright = dy < 0 ? -dy : dy;
    if (sideways < DISTANCE_PX && upright < DISTANCE_PX)
        return Verdict::Pending;
    if (sideways >= AXIS_RATIO * upright)
        return dx < 0 ? Verdict::Left : Verdict::Right;
    if (upright >= AXIS_RATIO * sideways)
        return dy < 0 ? Verdict::Up : Verdict::Down;
    return Verdict::Diagonal;
}

constexpr const char *name(Verdict verdict) {
    return verdict == Verdict::Left       ? "left"
           : verdict == Verdict::Right    ? "right"
           : verdict == Verdict::Up       ? "up"
           : verdict == Verdict::Down     ? "down"
           : verdict == Verdict::Diagonal ? "diagonal"
                                          : "none";
}

} // namespace swipe

#endif // SWIPE_H
