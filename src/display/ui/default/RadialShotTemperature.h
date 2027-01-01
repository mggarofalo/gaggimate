#ifndef RADIALSHOTTEMPERATURE_H
#define RADIALSHOTTEMPERATURE_H

#include <cstdint>
#include <display/core/TemperatureMargin.h>

// The colour of the shot view's temperature number (openspec/specs/shot-view/spec.md). No LVGL or Arduino types:
// test/test_radial_shot covers it.
namespace radial_shot {

enum class TempState : int8_t { Low = -1, InRange = 0, High = 1 };

constexpr int TEMP_DWELL_SAMPLES = 4; // a new colour shows after it has held this many samples (1 s)
// After the target changes the boiler is given this long per degree of the change to arrive, and never more than the
// cap. 2 s per degree is 0.5 °C/s: the machine's recorded rises between 80 and 105 °C with no shot running have a
// median of 0.54 °C/s (fourteen days of telemetry to 2027-01-01, nineteen 20 s windows above 0.3 °C/s).
constexpr uint32_t TEMP_WAIT_MS_PER_DEGREE = 2000;
constexpr uint32_t TEMP_WAIT_MAX_MS = 30000;

// Whole degrees, cut down as the firmware's screens and its "Temperature not stable" check cut them.
inline int wholeDegrees(float celsius) { return static_cast<int>(celsius); }

// Where a reading is against its target, both in whole degrees.
inline TempState judgeTemperature(int shown, int target) {
    const float margin = temperature_margin::of(static_cast<float>(target));
    const float off = static_cast<float>(shown - target);
    return off > margin ? TempState::High : off < -margin ? TempState::Low : TempState::InRange;
}

// One shot's temperature: the number to show and its colour now, and the reading a finished shot keeps.
class Temperature {
  public:
    struct Seen {
        int shown = 0;
        TempState state = TempState::InRange;
    };

    void reset() { *this = Temperature{}; }

    // One sample, every 250 ms: the reading and the target in force, in °C. A reading that is not above zero is no
    // reading; without a target the number shows and nothing is judged.
    void sample(uint32_t elapsedMs, float reading, float targetInForce) {
        if (!(reading > 0.0f))
            return;
        known_ = true;
        now_.shown = wholeDegrees(reading);
        const int target = wholeDegrees(targetInForce);
        if (target <= 0)
            return;
        const TempState raw = judgeTemperature(now_.shown, target);
        if (judged_ && target != target_) { // the target changed: the boiler gets time to follow
            const uint32_t degrees = static_cast<uint32_t>(target > target_ ? target - target_ : target_ - target);
            const uint32_t wait = degrees * TEMP_WAIT_MS_PER_DEGREE;
            waiting_ = true;
            waitEndsMs_ = elapsedMs + (wait < TEMP_WAIT_MAX_MS ? wait : TEMP_WAIT_MAX_MS);
            candidateRun_ = 0;
        }
        target_ = target;
        if (waiting_) {
            if (raw != TempState::InRange && elapsedMs < waitEndsMs_)
                return; // held: the colour stays, and this reading is not one the shot is judged by
            waiting_ = false;
        }
        if (!judged_) {
            judged_ = true;
            now_.state = raw;
        } else if (raw == now_.state) {
            candidateRun_ = 0;
        } else if (candidateRun_ > 0 && raw == candidate_) {
            if (++candidateRun_ >= TEMP_DWELL_SAMPLES) {
                now_.state = raw;
                candidateRun_ = 0;
            }
        } else {
            candidate_ = raw;
            candidateRun_ = 1;
        }
        const int off = now_.shown - target;
        if (!ranged_ || off < lowestOff_) {
            lowestOff_ = off;
            lowest_ = Seen{now_.shown, raw};
        }
        if (!ranged_ || off > highestOff_) {
            highestOff_ = off;
            highest_ = Seen{now_.shown, raw};
        }
        ranged_ = true;
    }

    bool known() const { return known_; } // a reading has arrived
    Seen now() const { return now_; }

    // What a finished shot keeps on screen: its lowest reading against the target, or its highest when the boiler ran
    // too hot and strayed further that way. False when no reading was judged.
    bool hasWorst() const { return ranged_; }
    bool worstIsHighest() const { return ranged_ && highest_.state == TempState::High && highestOff_ > -lowestOff_; }
    Seen worst() const { return worstIsHighest() ? highest_ : lowest_; }

  private:
    bool known_ = false;
    bool judged_ = false; // now_.state is a judgement
    bool ranged_ = false; // lowest_ and highest_ are readings
    bool waiting_ = false;
    Seen now_;
    int target_ = 0;
    uint32_t waitEndsMs_ = 0;
    TempState candidate_ = TempState::InRange;
    int candidateRun_ = 0;
    Seen lowest_, highest_;
    int lowestOff_ = 0, highestOff_ = 0;
};

} // namespace radial_shot

#endif // RADIALSHOTTEMPERATURE_H
