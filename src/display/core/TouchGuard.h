#ifndef TOUCHGUARD_H
#define TOUCHGUARD_H

// Which touches count as taps, and when the commanding controls take them (openspec/specs/touch-guards). No Arduino
// or LVGL types, so `pio test -e native -f test_touch_guard` covers it. display/ui/default/TouchGuards.cpp applies it.

namespace touch_guard {

constexpr int TRAVEL_LIMIT_PX = 14;      // a finger that went further from where it landed did not tap
constexpr unsigned long SETTLE_MS = 700; // how long a newly shown screen's commanding controls ignore taps

// One press, from where the finger lands. Remembers the farthest it got, so sliding away and back is not a tap.
class Press {
  public:
    void land(int x, int y) {
        landedX = x;
        landedY = y;
        farthestSquared = 0;
    }

    void moveTo(int x, int y) {
        const long dx = x - landedX;
        const long dy = y - landedY;
        const long squared = dx * dx + dy * dy;
        if (squared > farthestSquared)
            farthestSquared = squared;
    }

    bool isTap() const { return farthestSquared <= static_cast<long>(TRAVEL_LIMIT_PX) * TRAVEL_LIMIT_PX; }

  private:
    int landedX = 0;
    int landedY = 0;
    long farthestSquared = 0;
};

// Whether what appeared at `shownAt` has been up long enough. Both are millis(); correct across its wrap.
constexpr bool settled(unsigned long now, unsigned long shownAt) { return now - shownAt >= SETTLE_MS; }

} // namespace touch_guard

#endif // TOUCHGUARD_H
