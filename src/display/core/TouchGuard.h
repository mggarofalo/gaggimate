#ifndef TOUCHGUARD_H
#define TOUCHGUARD_H

// Which touches count as taps, and when the commanding controls take them (openspec/specs/touch-guards). No Arduino
// or LVGL types, so `pio test -e native -f test_touch_guard` covers it. display/ui/default/TouchGuards.cpp applies it.

#include "Swipe.h"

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
        bool landed;  // the finger came down on this sample
        bool lifted;  // it left the glass on this one; the press's last point is the sample before
        bool decided; // the drag got its direction on this one
    };

    // One sample: the point, whether the finger is on the glass, and when (milliseconds, any clock that wraps as
    // unsigned long does). `holdMs` is the long-press time of whatever takes the press. Every sample the driver
    // gives, in order.
    Step feed(int x, int y, bool pressed, unsigned long now, unsigned long holdMs) {
        if (!pressed) {
            const bool lifted = down;
            down = false;
            if (lifted) {
                upAfter = now - lastAt;
                liftedAt = now;
                everLifted = true;
            }
            // A drag that lifts with no direction is judged once more, where it was heading (swipe::carried): the
            // finger was last seen up to one read before it lifted.
            bool decided = false;
            if (lifted && what == Kind::Drag && !swipe::hasDirection(swipeVerdict)) {
                const swipe::Verdict heading = swipe::judge(dx() + swipe::carried(lastStepDx(), lastStepMs(), upAfter),
                                                            dy() + swipe::carried(lastStepDy(), lastStepMs(), upAfter));
                if (swipe::hasDirection(heading)) {
                    swipeVerdict = heading;
                    atLift = true;
                    decided = true;
                }
            }
            return {false, lifted, decided};
        }
        const bool landed = !down;
        if (landed) {
            down = true;
            landedX = x;
            landedY = y;
            landedAt = now;
            farthestSquared = 0;
            what = Kind::Tap;
            swipeVerdict = swipe::Verdict::Pending;
            atLift = false;
            upAfter = 0;
            afterLift = everLifted;
            sinceLift = everLifted ? now - liftedAt : 0;
            sampleCount = 0;
            longestGap = 0;
            lastX = x;
            lastY = y;
            lastAt = now;
        } else if (now - lastAt > longestGap) {
            longestGap = now - lastAt;
        }
        previousX = lastX;
        previousY = lastY;
        previousAt = lastAt;
        lastX = x;
        lastY = y;
        lastAt = now;
        sampleCount++;
        const long squared = static_cast<long>(dx()) * dx() + static_cast<long>(dy()) * dy();
        if (squared > farthestSquared)
            farthestSquared = squared;
        // Movement seen on a sample counts before the time at which it was seen.
        if (what == Kind::Tap && !isTap())
            what = Kind::Drag;
        else if (what == Kind::Tap && now - landedAt > holdMs)
            what = Kind::Hold;
        // A drag is judged on every sample until it has a direction, and then no more: a slanting one may yet
        // straighten. A hold is never a swipe.
        bool decided = false;
        if (what == Kind::Drag && !swipe::hasDirection(swipeVerdict)) {
            swipeVerdict = swipe::judge(dx(), dy());
            decided = swipe::hasDirection(swipeVerdict);
        }
        return {landed, false, decided};
    }

    // Of the press that is down, or of the last one once it has lifted.
    Kind kind() const { return what; }

    // What the drag is: Pending until it is far enough to say, Diagonal while it slants, and a direction for good
    // once it has one. Pending for a tap or a hold always.
    swipe::Verdict verdict() const { return swipeVerdict; }

    // Whether the direction was given at the lift, from where the finger was heading.
    bool judgedAtLift() const { return atLift; }

    // From where the finger landed to its last point on the glass, when that was, and what the samples were like.
    int dx() const { return lastX - landedX; }
    int dy() const { return lastY - landedY; }
    unsigned long durationMs() const { return lastAt - landedAt; }
    int samples() const { return sampleCount; }
    unsigned long longestGapMs() const { return longestGap; } // between two samples of the press

    // The last step: from the sample before the last to the last. What a judgement at the lift carries the finger by.
    int lastStepDx() const { return lastX - previousX; }
    int lastStepDy() const { return lastY - previousY; }
    unsigned long lastStepMs() const { return lastAt - previousAt; }

    // Whether the finger is on the glass and, once it is not, how long after the last sample the read that found it
    // up came.
    bool isDown() const { return down; }
    unsigned long liftedAfterMs() const { return upAfter; }

    // Whether a press lifted before this one landed, and how long before. A press that lands within one read of a
    // lift is one stroke in two parts: the touch driver lost the finger for a read.
    bool followsALift() const { return afterLift; }
    unsigned long sinceLastLiftMs() const { return sinceLift; }

    // Whether it never left the tap circle, so that lifting clicks. A hold that then slid away is neither a tap nor a
    // drag.
    bool isTap() const { return farthestSquared <= static_cast<long>(TRAVEL_LIMIT_PX) * TRAVEL_LIMIT_PX; }

  private:
    bool down = false;
    int landedX = 0;
    int landedY = 0;
    unsigned long landedAt = 0;
    int lastX = 0;
    int lastY = 0;
    unsigned long lastAt = 0;
    int previousX = 0; // the sample before the last
    int previousY = 0;
    unsigned long previousAt = 0;
    long farthestSquared = 0;
    Kind what = Kind::Tap;
    swipe::Verdict swipeVerdict = swipe::Verdict::Pending;
    bool atLift = false;
    unsigned long upAfter = 0;
    bool everLifted = false;
    unsigned long liftedAt = 0;
    bool afterLift = false;
    unsigned long sinceLift = 0;
    int sampleCount = 0;
    unsigned long longestGap = 0;
};

// Whether what appeared at `shownAt` has been up long enough. Both are millis(); correct across its wrap.
constexpr bool settled(unsigned long now, unsigned long shownAt) { return now - shownAt >= SETTLE_MS; }

} // namespace touch_guard

#endif // TOUCHGUARD_H
