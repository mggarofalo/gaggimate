#ifndef TOUCHGUARD_H
#define TOUCHGUARD_H

// Which touches count as taps, and when the commanding controls take them (openspec/specs/touch-guards). No Arduino
// or LVGL types, so `pio test -e native -f test_touch_guard` covers it. display/ui/default/TouchGuards.cpp applies it.

namespace touch_guard {

constexpr int TRAVEL_LIMIT_PX = 14;      // a finger that went further from where it landed did not tap
constexpr unsigned long SETTLE_MS = 700; // how long a newly shown screen's commanding controls ignore taps

// One press, from the touch screen's own samples: where the finger landed, the farthest it got from there (so
// sliding away and back is not a tap), and what the press became, whatever the finger crossed and whatever LVGL made
// of the press meanwhile.
class Press {
  public:
    // What the press is, whichever came first, and then for good.
    enum class Kind {
        Tap,  // inside the tap circle and not yet held
        Hold, // a sample found it still inside the circle after the long-press time
        Drag, // it left the circle before that
    };

    // What a sample was for the press.
    struct Step {
        bool landed; // the finger came down on this sample
        bool lifted; // it left the glass on this one; the press's last point is the sample before
    };

    // One sample: the point, whether the finger is on the glass, and when (milliseconds, any clock that wraps as
    // unsigned long does). `holdMs` is the long-press time of whatever takes the press. Every sample the driver
    // gives, in order.
    Step feed(int x, int y, bool pressed, unsigned long now, unsigned long holdMs) {
        if (!pressed) {
            const bool lifted = down;
            down = false;
            return {false, lifted};
        }
        const bool landed = !down;
        if (landed) {
            down = true;
            landedX = x;
            landedY = y;
            landedAt = now;
            farthestSquared = 0;
            what = Kind::Tap;
        }
        const long dx = x - landedX;
        const long dy = y - landedY;
        const long squared = dx * dx + dy * dy;
        if (squared > farthestSquared)
            farthestSquared = squared;
        // Movement seen on a sample counts before the time at which it was seen.
        if (what == Kind::Tap && !isTap())
            what = Kind::Drag;
        else if (what == Kind::Tap && now - landedAt > holdMs)
            what = Kind::Hold;
        return {landed, false};
    }

    // Of the press that is down, or of the last one once it has lifted.
    Kind kind() const { return what; }

    // Whether it never left the tap circle, so that lifting clicks. A hold that then slid away is neither a tap nor a
    // drag.
    bool isTap() const { return farthestSquared <= static_cast<long>(TRAVEL_LIMIT_PX) * TRAVEL_LIMIT_PX; }

  private:
    bool down = false;
    int landedX = 0;
    int landedY = 0;
    unsigned long landedAt = 0;
    long farthestSquared = 0;
    Kind what = Kind::Tap;
};

// Whether what appeared at `shownAt` has been up long enough. Both are millis(); correct across its wrap.
constexpr bool settled(unsigned long now, unsigned long shownAt) { return now - shownAt >= SETTLE_MS; }

} // namespace touch_guard

#endif // TOUCHGUARD_H
