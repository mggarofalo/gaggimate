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

// Left, right, up and down are directions: once a drag has one, it keeps it for the rest of the press. Pending and
// Diagonal are not, and a drag is judged again on every sample until it has one (touch_guard::Press does).
constexpr bool hasDirection(Verdict verdict) { return verdict != Verdict::Pending && verdict != Verdict::Diagonal; }

// `dx` and `dy` are the finger's displacement from where it landed, in pixels, y downwards.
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

// The touch screen is read at intervals and reports no point once the finger is up, so a finger that lifts while it
// moves was last seen short of where it got to. This is how much further along one axis it is taken to have gone
// by the read that found it lifted: at the speed of its last step (`lastStep` pixels in `stepMs`) for the `sinceMs`
// since, and never more than that one step. A finger that had stopped is carried nowhere.
constexpr int carried(int lastStep, unsigned long stepMs, unsigned long sinceMs) {
    return stepMs == 0 ? 0
                       : static_cast<int>(static_cast<long>(lastStep) * static_cast<long>(sinceMs < stepMs ? sinceMs : stepMs) /
                                          static_cast<long>(stepMs));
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
