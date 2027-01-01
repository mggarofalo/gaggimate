#ifndef RADIALSHOTMODEL_H
#define RADIALSHOTMODEL_H

#include "RadialShotTemperature.h"

#include <cstddef>
#include <cstdint>

// One shot as the shot view shows it (openspec/specs/shot-view/spec.md): its samples, the span of its ring, the value
// scale pressure and flow share, its plan, and its numbers as text. RadialShotPaint.h turns it into pixels. No LVGL
// or Arduino types, so native tests cover it: test/test_radial_shot.
namespace radial_shot {

constexpr uint32_t SAMPLE_MS = 250;
constexpr int MAX_SAMPLES = 2400;                            // ten minutes; the picture stops there, the numbers go on
constexpr uint32_t MAX_PICTURE_MS = MAX_SAMPLES * SAMPLE_MS; // 600 s
constexpr uint32_t SEGMENT_MS = 10000;                       // the time band's segments, and the step a ring grows by
constexpr uint32_t MIN_SPAN_MS = SEGMENT_MS;
constexpr uint32_t OVERRUN_MS = 1000;  // a shot this far past its ring's span makes the ring longer
constexpr size_t MAX_PLAN_PHASES = 16; // phases past this many are not planned ahead

constexpr int SCALE_STEPS[] = {4, 8, 12, 16};   // tops of the value scale; bar and ml/s share it
constexpr float SCALE_HEADROOM = 1.1f;          // the first top holds the plan's highest target times this
constexpr uint32_t SCALE_SAID_MS = 2000;        // how long the screen says the scale grew
constexpr uint32_t SCALE_WIPE_MS = 750;         // how long the bands take to be redrawn to a new scale
constexpr uint32_t SCALE_QUIET_MS = 500;        // growth this early is not announced
constexpr float PRESSURE_ASKED_BAR = 2.0f;      // a phase that asks for this much should build pressure
constexpr uint32_t PRESSURE_PATIENCE_MS = 8000; // how long a phase may take before a shortfall is said
constexpr float NO_PRESSURE_BAR = 1.0f;
constexpr float UNDER_PRESSURE_BAR = 1.0f; // average flow counts samples above this

enum class Controlled : uint8_t { None, Pressure, Flow };
enum class View : uint8_t { Dial, Glance };
// Why the brew ended, as the firmware recorded it.
enum class Exit : uint8_t { Finished, TargetReached, Stopped, Safety };

// One phase of the profile. A target that is not above zero is not drawn (a phase that takes its target from the
// reading at its start is such a phase until it starts).
struct PlanPhase {
    uint32_t durationMs = 0;
    Controlled controlled = Controlled::None;
    float target = 0.0f;
};

struct Plan {
    PlanPhase phases[MAX_PLAN_PHASES];
    size_t count = 0;
    float targetWeight = 0.0f; // grams the brew stops at; 0 when it does not stop on weight
    float dose = 0.0f;         // grams of coffee in; 0 when the profile has none
};

// What one render pass read.
struct Reading {
    float pressure = 0.0f;                    // bar
    float flow = 0.0f;                        // pump flow, ml/s
    Controlled controlled = Controlled::None; // what the pump is told to follow now
    float target = 0.0f;                      // the target applied to it now
    float temperature = 0.0f;                 // boiler, °C as displayed; 0 when unknown
    float temperatureTarget = 0.0f;           // the target in force, °C
    bool scale = false;                       // the weight comes from a scale
    float weight = 0.0f;                      // g
};

// The smallest step that holds `value`; the largest when none does.
inline int scaleTopFor(float value) {
    for (const int step : SCALE_STEPS)
        if (value <= static_cast<float>(step))
            return step;
    return SCALE_STEPS[sizeof(SCALE_STEPS) / sizeof(SCALE_STEPS[0]) - 1];
}

namespace text {

// Text is written without printf: the UI task's stack is small and these run on every pass. A Writer never writes
// past its buffer and always ends the text.
class Writer {
  public:
    template <size_t N> explicit Writer(char (&buffer)[N]) : at_(buffer), end_(buffer + N - 1) { *at_ = '\0'; }

    Writer &put(const char *text) {
        while (*text != '\0' && at_ < end_)
            *at_++ = *text++;
        *at_ = '\0';
        return *this;
    }

    Writer &whole(uint32_t value) {
        char digits[10];
        int count = 0;
        do {
            digits[count++] = static_cast<char>('0' + value % 10);
            value /= 10;
        } while (value != 0);
        while (count > 0 && at_ < end_)
            *at_++ = digits[--count];
        *at_ = '\0';
        return *this;
    }

    // "9.0" for 9.04, "12.5" for 12.46; nothing below 0.0 or above 999.9.
    Writer &tenths(float value) {
        const uint32_t scaled = toTenths(value);
        whole(scaled / 10);
        put(".");
        return whole(scaled % 10);
    }

    // "9" for 9.0, "2.5" for 2.5: a target as a profile states it.
    Writer &trimmed(float value) {
        const uint32_t scaled = toTenths(value);
        return scaled % 10 == 0 ? whole(scaled / 10) : tenths(value);
    }

  private:
    static uint32_t toTenths(float value) {
        if (!(value > 0.0f))
            return 0;
        if (value > 999.9f)
            return 9999;
        return static_cast<uint32_t>(value * 10.0f + 0.5f);
    }

    char *at_;
    char *end_;
};

} // namespace text

// The colour of a piece of text.
enum class Tone : uint8_t { Text, Soft, Pressure, Flow, Weight, Warn, TempLow, TempInRange, TempHigh };

inline Tone toneOf(TempState state) {
    return state == TempState::Low ? Tone::TempLow : state == TempState::High ? Tone::TempHigh : Tone::TempInRange;
}

// The words and numbers of a view. Empty text is not shown.
struct Readout {
    struct Column {
        char value[8] = "";
        char caption[16] = "";
        Tone tone = Tone::Text;
    };
    char note[20] = ""; // the top line
    Tone noteTone = Tone::Soft;
    char hero[8] = ""; // the largest number: what ends the shot
    char heroUnit[4] = "";
    Tone heroTone = Tone::Text;
    char sub[36] = ""; // under it: its target, or the finished shot's time and ratio
    bool subStrong = false;
    int columns = 0;
    Column column[3];
    char temperature[8] = "";
    char temperatureUnit[16] = "";
    Tone temperatureTone = Tone::TempInRange;
    char scaleTop[4] = "";  // the value scale's top, for the two labels where the bands start
    bool scaleSaid = false; // the scale has just grown: those labels are bright
};

// One shot.
class Shot {
  public:
    struct Sample {
        uint16_t pressure = 0; // hundredths of a bar
        uint16_t flow = 0;     // hundredths of a ml/s
        uint16_t target = 0;   // hundredths; 0 for none
        Controlled controlled = Controlled::None;
    };

    struct Phase {
        uint32_t startMs = 0; // where it began, or where the plan now puts it
        uint32_t durationMs = 0;
        Controlled controlled = Controlled::None;
        float target = 0.0f;
        bool begun = false;
    };

    // A new shot on this plan. Nothing of the last one is kept.
    void start(const Plan &plan) {
        phaseCount_ = plan.count < MAX_PLAN_PHASES ? plan.count : MAX_PLAN_PHASES;
        uint32_t planned = 0;
        float highest = 0.0f;
        for (size_t i = 0; i < phaseCount_; i++) {
            const PlanPhase &from = plan.phases[i];
            phases_[i] = Phase{planned, from.durationMs, from.controlled, from.target, i == 0};
            planned += from.durationMs;
            highest = from.target > highest ? from.target : highest;
        }
        current_ = 0;
        planEndMs_ = planned;
        spanMs_ = planned > MIN_SPAN_MS ? planned : MIN_SPAN_MS;
        spanMs_ = spanMs_ < MAX_PICTURE_MS ? spanMs_ : MAX_PICTURE_MS;
        top_ = topBefore_ = scaleTopFor(highest * SCALE_HEADROOM > 0.1f ? highest * SCALE_HEADROOM : 0.1f);
        grew_ = false;
        grewAtMs_ = 0;
        targetWeight_ = plan.targetWeight > 0.0f ? plan.targetWeight : 0.0f;
        dose_ = plan.dose > 0.0f ? plan.dose : 0.0f;
        count_ = 0;
        nowMs_ = 0;
        running_ = true;
        exit_ = Exit::Finished;
        last_ = Reading{};
        peak_ = peakAsked_ = 0.0f;
        flowSum_ = flowSumUnderPressure_ = 0.0f;
        flowSamples_ = flowSamplesUnderPressure_ = 0;
        temperature_.reset();
    }

    // The brew moved to phase `index`, `startedMs` after the shot started.
    void phaseChanged(size_t index, uint32_t startedMs) {
        if (!running_ || phaseCount_ == 0)
            return;
        index = index < phaseCount_ ? index : phaseCount_ - 1;
        for (size_t i = current_ + 1; i <= index; i++) {
            phases_[i].startMs = startedMs;
            phases_[i].begun = true;
        }
        current_ = index > current_ ? index : current_;
        anchorPlan();
    }

    // What the pass read, `elapsedMs` after the shot started.
    void record(uint32_t elapsedMs, const Reading &reading) {
        if (!running_)
            return;
        nowMs_ = elapsedMs > nowMs_ ? elapsedMs : nowMs_;
        last_ = reading;
        const uint32_t slot = nowMs_ / SAMPLE_MS;
        const int index = slot < static_cast<uint32_t>(MAX_SAMPLES) ? static_cast<int>(slot) : MAX_SAMPLES - 1;
        // The first reading of a sample period: averages and the temperature's dwell count these. Periods are counted
        // on past the last sample the picture keeps.
        const bool fresh = count_ == 0 || slot > period_;
        period_ = slot;
        const Sample sample{hundredths(reading.pressure), hundredths(reading.flow),
                            reading.controlled == Controlled::None ? static_cast<uint16_t>(0) : hundredths(reading.target),
                            reading.controlled};
        for (int i = count_; i < index; i++)
            samples_[i] = sample; // a pass that came late fills the periods it missed
        samples_[index] = sample; // the latest reading of its period
        count_ = index + 1;
        peak_ = reading.pressure > peak_ ? reading.pressure : peak_;
        const float asked = reading.controlled == Controlled::Pressure ? reading.target : 0.0f;
        peakAsked_ = asked > peakAsked_ ? asked : peakAsked_;
        if (fresh) {
            flowSum_ += reading.flow;
            flowSamples_++;
            if (reading.pressure > UNDER_PRESSURE_BAR) {
                flowSumUnderPressure_ += reading.flow;
                flowSamplesUnderPressure_++;
            }
            temperature_.sample(nowMs_, reading.temperature, reading.temperatureTarget);
        }
        const float highest = reading.pressure > reading.flow ? reading.pressure : reading.flow;
        if (highest > static_cast<float>(top_) && scaleTopFor(highest) > top_) {
            topBefore_ = top_;
            top_ = scaleTopFor(highest);
            grew_ = true;
            grewAtMs_ = nowMs_;
        }
        if (nowMs_ > spanMs_ + OVERRUN_MS && spanMs_ < MAX_PICTURE_MS) {
            const uint32_t longer = (nowMs_ + SEGMENT_MS - 1) / SEGMENT_MS * SEGMENT_MS;
            spanMs_ = longer < MAX_PICTURE_MS ? longer : MAX_PICTURE_MS;
        }
        anchorPlan();
    }

    // The brew ended `elapsedMs` after it started.
    void finish(uint32_t elapsedMs, Exit exit) {
        if (!running_)
            return;
        nowMs_ = elapsedMs > nowMs_ ? elapsedMs : nowMs_;
        running_ = false;
        exit_ = exit;
    }

    // The scale's reading after the pump stopped: what reached the cup.
    void weigh(float grams) {
        if (!running_ && last_.scale)
            last_.weight = grams;
    }

    bool running() const { return running_; }
    uint32_t nowMs() const { return nowMs_; }                                                // time run
    uint32_t pictureMs() const { return nowMs_ < MAX_PICTURE_MS ? nowMs_ : MAX_PICTURE_MS; } // time drawn
    uint32_t spanMs() const { return spanMs_; }                                              // the ring's span
    uint32_t planEndMs() const { return planEndMs_; } // when the plan now says the shot ends
    int samples() const { return count_; }
    const Sample &sample(int index) const { return samples_[index]; }
    size_t phaseCount() const { return phaseCount_; }
    const Phase &phase(size_t index) const { return phases_[index]; }
    size_t currentPhase() const { return current_; }
    Exit exit() const { return exit_; }

    // The phase the plan puts `ms` in.
    size_t phaseAt(uint32_t ms) const {
        size_t at = 0;
        for (size_t i = 1; i < phaseCount_; i++)
            if (ms >= phases_[i].startMs)
                at = i;
        return at;
    }

    // The target the plan has at `ms`, a time ahead of now, in `controlled`'s band; not above zero for none.
    float plannedTarget(uint32_t ms, Controlled &controlled) const {
        controlled = Controlled::None;
        if (phaseCount_ == 0)
            return 0.0f;
        const Phase &planned = phases_[phaseAt(ms)];
        if (planned.target > 0.0f) {
            controlled = planned.controlled;
            return planned.target;
        }
        if (&planned != &phases_[current_])
            return 0.0f;
        controlled = last_.controlled; // a phase that took its target from a reading: what is applied now
        return last_.controlled == Controlled::None ? 0.0f : last_.target;
    }

    int top() const { return top_; }             // the value scale's top
    int topBefore() const { return topBefore_; } // before it last grew
    // The scale grew a moment ago and the screen says so.
    bool scaleSaid() const { return running_ && grew_ && grewAtMs_ > SCALE_QUIET_MS && nowMs_ - grewAtMs_ < SCALE_SAID_MS; }
    // How much of the trace is drawn to the new scale, in thousandths: 1000 except while the wipe runs.
    uint32_t wipePermille() const {
        if (!scaleSaid())
            return 1000;
        const uint32_t since = nowMs_ - grewAtMs_;
        return since >= SCALE_WIPE_MS ? 1000 : since * 1000 / SCALE_WIPE_MS;
    }

    float peakPressure() const { return peak_; }
    // While the puck was under pressure; over the whole shot when it never was.
    float averageFlow() const {
        if (flowSamplesUnderPressure_ > 0)
            return flowSumUnderPressure_ / static_cast<float>(flowSamplesUnderPressure_);
        return flowSamples_ > 0 ? flowSum_ / static_cast<float>(flowSamples_) : 0.0f;
    }

    const Reading &reading() const { return last_; }
    const Temperature &temperature() const { return temperature_; }
    bool hasWeight() const { return last_.scale; }
    bool endsOnWeight() const { return last_.scale && targetWeight_ > 0.0f; }
    // How full the centre is, in thousandths.
    uint32_t weightPermille() const {
        if (!endsOnWeight() || !(last_.weight > 0.0f))
            return 0;
        return last_.weight >= targetWeight_ ? 1000 : static_cast<uint32_t>(last_.weight / targetWeight_ * 1000.0f);
    }

    // The words and numbers `view` shows now.
    void read(View view, Readout &out) const {
        out = Readout{};
        const bool pressureControlled = last_.controlled == Controlled::Pressure && last_.target > 0.0f;
        const bool flowControlled = last_.controlled == Controlled::Flow && last_.target > 0.0f;
        writeNote(view, pressureControlled, out);

        const uint32_t seconds = nowMs_ / 1000;
        const float finishedSeconds = static_cast<float>(nowMs_) / 1000.0f;
        if (hasWeight()) {
            text::Writer(out.hero).tenths(last_.weight);
            text::Writer(out.heroUnit).put("g");
            out.heroTone = endsOnWeight() ? Tone::Weight : Tone::Text;
            text::Writer sub(out.sub);
            if (!running_) {
                sub.put("in ").tenths(finishedSeconds).put(" s");
                if (dose_ > 0.0f)
                    sub.put(" \xE2\x80\xA2 1 : ").tenths(last_.weight / dose_); // a bullet
                out.subStrong = true;
            } else if (targetWeight_ > 0.0f) {
                sub.put("of ").trimmed(targetWeight_).put(" g");
            }
        } else {
            text::Writer hero(out.hero);
            if (running_)
                hero.whole(seconds);
            else
                hero.tenths(finishedSeconds);
            text::Writer(out.heroUnit).put("s");
            if (running_)
                text::Writer(out.sub).put("of ").whole((spanMs_ + 500) / 1000).put(" s");
        }

        if (hasWeight() && running_) {
            Readout::Column &time = out.column[out.columns++];
            text::Writer(time.value).whole(seconds);
            text::Writer(time.caption).put("of ").whole((spanMs_ + 500) / 1000).put(" s");
        }
        Readout::Column &pressure = out.column[out.columns++];
        pressure.tone = Tone::Pressure;
        text::Writer(pressure.value).tenths(running_ ? last_.pressure : peak_);
        text::Writer pressureCaption(pressure.caption);
        if (!running_)
            pressureCaption.put("peak bar");
        else if (pressureControlled)
            pressureCaption.put("of ").trimmed(last_.target).put(" bar");
        else
            pressureCaption.put("bar");
        Readout::Column &flow = out.column[out.columns++];
        flow.tone = Tone::Flow;
        text::Writer(flow.value).tenths(running_ ? last_.flow : averageFlow());
        text::Writer flowCaption(flow.caption);
        if (!running_)
            flowCaption.put("avg ml/s");
        else if (flowControlled)
            flowCaption.put("of ").trimmed(last_.target).put(" ml/s");
        else
            flowCaption.put("ml/s");

        if (temperature_.known()) {
            const bool worst = !running_ && temperature_.hasWorst();
            const Temperature::Seen seen = worst ? temperature_.worst() : temperature_.now();
            text::Writer(out.temperature).whole(static_cast<uint32_t>(seen.shown > 0 ? seen.shown : 0));
            text::Writer unit(out.temperatureUnit);
            unit.put("\xC2\xB0"
                     "C"); // the degree sign
            if (worst)
                unit.put(temperature_.worstIsHighest() ? " highest" : " lowest");
            out.temperatureTone = toneOf(seen.state);
        }
        text::Writer(out.scaleTop).whole(static_cast<uint32_t>(top_));
        out.scaleSaid = scaleSaid();
    }

  private:
    static uint16_t hundredths(float value) {
        if (!(value > 0.0f))
            return 0;
        return value > 650.0f ? static_cast<uint16_t>(65000) : static_cast<uint16_t>(value * 100.0f + 0.5f);
    }

    // Later phases follow the real start of the current one: they begin where it is planned to end, or now if that
    // has passed.
    void anchorPlan() {
        if (phaseCount_ == 0)
            return;
        const uint32_t planned = phases_[current_].startMs + phases_[current_].durationMs;
        uint32_t cursor = planned > nowMs_ ? planned : nowMs_;
        for (size_t i = current_ + 1; i < phaseCount_; i++) {
            phases_[i].startMs = cursor;
            cursor += phases_[i].durationMs;
        }
        planEndMs_ = cursor;
    }

    // The top line: a pressure shortfall, the scale change, or how the shot ended.
    void writeNote(View view, bool pressureControlled, Readout &out) const {
        text::Writer note(out.note);
        if (running_) {
            const uint32_t phaseStart = phaseCount_ > 0 ? phases_[current_].startMs : 0;
            const bool patient = nowMs_ >= phaseStart + PRESSURE_PATIENCE_MS;
            const bool asked = pressureControlled && last_.target >= PRESSURE_ASKED_BAR && patient;
            if (asked && last_.pressure < 0.5f * last_.target) {
                note.put(last_.pressure < NO_PRESSURE_BAR ? "No pressure" : "Low pressure");
                out.noteTone = Tone::Warn;
            } else if (view == View::Dial && scaleSaid()) {
                note.put("Scale now 0-").whole(static_cast<uint32_t>(top_));
            }
            return;
        }
        if (peak_ < NO_PRESSURE_BAR && nowMs_ > PRESSURE_PATIENCE_MS && peakAsked_ >= PRESSURE_ASKED_BAR) {
            note.put("No pressure built");
            out.noteTone = Tone::Warn;
            return;
        }
        switch (exit_) {
        case Exit::TargetReached:
            note.put("Target reached");
            break;
        case Exit::Stopped:
            note.put("Stopped");
            break;
        case Exit::Safety:
            note.put("Safety stop");
            break;
        case Exit::Finished:
            note.put("Finished");
            break;
        }
    }

    Phase phases_[MAX_PLAN_PHASES];
    size_t phaseCount_ = 0;
    size_t current_ = 0;
    uint32_t planEndMs_ = 0;
    uint32_t spanMs_ = MIN_SPAN_MS;
    int top_ = SCALE_STEPS[0];
    int topBefore_ = SCALE_STEPS[0];
    bool grew_ = false;
    uint32_t grewAtMs_ = 0;
    float targetWeight_ = 0.0f;
    float dose_ = 0.0f;
    int count_ = 0;
    uint32_t period_ = 0; // the sample period of the latest reading, counted past the last sample kept
    uint32_t nowMs_ = 0;
    bool running_ = false;
    Exit exit_ = Exit::Finished;
    Reading last_;
    float peak_ = 0.0f;
    float peakAsked_ = 0.0f;
    float flowSum_ = 0.0f;
    float flowSumUnderPressure_ = 0.0f;
    uint32_t flowSamples_ = 0;
    uint32_t flowSamplesUnderPressure_ = 0;
    Temperature temperature_;
    Sample samples_[MAX_SAMPLES];
};

// A puck that is not there: pressure and flow that follow the applied target with a short lag, as the simulator's
// controller does. The tests script their shots with it, and a bench build (GM_SHOT_VIEW_DEMO) shows it in place of
// the measured values, so the view can be seen on a machine that cannot pull a shot.
class ScriptedPuck {
  public:
    void reset() { *this = ScriptedPuck{}; }

    // The measurements `elapsedMs` into the shot, with the pump told to hold `target` of `controlled`. Everything
    // else of `reading` is left as it is.
    void step(Controlled controlled, float target, uint32_t elapsedMs, Reading &reading) {
        float pressureGoal = 0.0f, flowGoal = 0.0f;
        if (controlled == Controlled::Pressure && target > 0.0f) {
            pressureGoal = target;
            flowGoal = 4.0f - target * 0.3f;
            flowGoal = flowGoal < 0.5f ? 0.5f : flowGoal;
        } else if (controlled == Controlled::Flow && target > 0.0f) {
            flowGoal = target;
            pressureGoal = target * 4.0f > 11.0f ? 11.0f : target * 4.0f;
        }
        const uint32_t passed = elapsedMs > lastMs_ ? elapsedMs - lastMs_ : 0;
        lastMs_ = elapsedMs;
        // A first-order lag of 0.4 s, stepped in at most 50 ms so a late pass does not overshoot.
        for (uint32_t left = passed; left > 0;) {
            const uint32_t step = left > 50 ? 50 : left;
            const float part = static_cast<float>(step) / 400.0f;
            pressure_ += (pressureGoal - pressure_) * part;
            flow_ += (flowGoal - flow_) * part;
            left -= step;
        }
        reading.pressure = pressure_;
        reading.flow = flow_;
        reading.controlled = controlled;
        reading.target = target;
    }

  private:
    float pressure_ = 0.0f;
    float flow_ = 0.0f;
    uint32_t lastMs_ = 0;
};

} // namespace radial_shot

#endif // RADIALSHOTMODEL_H
