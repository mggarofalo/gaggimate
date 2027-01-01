#ifndef UNCOMMANDEDHEAT_H
#define UNCOMMANDEDHEAT_H

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <mutex>

#include "BoilerReport.h"

// Whether the boiler is being heated although the heater is commanded off (openspec/specs/uncommanded-heat). No
// Arduino types, so it is unit-tested on the host (test/test_uncommanded_heat), where it is replayed against the
// machine's own records.
//
// On 2027-01-01 the front-panel steam switch fed mains to the heater around the relay: the boiler went to 195 °C with
// the controller commanding nothing and its 170 °C trip latched. Firmware cannot cut that power. It can notice, say
// so, and refuse to command heat again until the owner has looked.
//
// Neither board measures what the heater draws. The display knows what the controller commanded (the on-fraction in
// its diagnostics) and what the boiler did (the raw temperature). Heat shows at the sensor late: after 12 s at full
// power the reading went on climbing for 20 s, by 15 °C (2026-12-31 20:20). So a rise is weighed against everything
// the heater was commanded to do over the time that could still be arriving:
//
//   the boiler is now at least MIN_EXCESS hotter than at any time from `lag` seconds ago back to the end of the
//   history, after allowing DEGREES_PER_ON_SECOND for every second the heater was commanded on in the last
//   lag + COAST_S seconds, and it got there as a ramp: half-way back it was in between.
//
// A heater does not move the reading by more than DEGREES_PER_ON_SECOND in a second either (1.1 to 1.3 °C at full
// power), so what a second rose beyond that, above the highest level the reading had reached, is a step of the
// sensor and is taken off the rise first. The ramp test alone passes a reading that stepped up twice. This removes
// what a raw sample does, a step within one report: a rise spread over two seconds, or four steps and more, is still
// a finding.
//
// The rule is asked at two lags. The short one finds a heater at full power soonest; the long one finds a heater at
// part power (a relay half shorted), which the short one never does. A second the display knows nothing about (no
// report, or a controller that sends no diagnostics) counts as the heater commanded on, so silence can never look
// like a heater that was off. The numbers and what they were checked against are in the design notes of the
// uncommanded-heat change under openspec/changes/archive/; change them here and replay the data again.
namespace uncommanded_heat {

// The display's own error, beside the controller's (ERROR_CODE_* stop at 6): shown as the system error code and
// written as `error=` in a flight record.
constexpr int ERROR_CODE = 100;

constexpr uint32_t BIN_MS = 1000;   // the history is kept by the second
constexpr size_t HISTORY_S = 90;    // seconds of history the rule looks at
constexpr size_t NOW_S = 3;         // "now" is the lowest reading of this many seconds: one high sample is not a rise
constexpr size_t LAGS[] = {20, 45}; // seconds back to where the rise is measured from
constexpr size_t LAG_COUNT = sizeof(LAGS) / sizeof(LAGS[0]);
constexpr size_t COAST_S = 20;                // heat commanded this long before the lag can still be arriving
constexpr float DEGREES_PER_ON_SECOND = 2.0f; // most the reading rises in, and for, a second of full power
constexpr float MIN_EXCESS = 8.0f;            // °C of rise the commanded heat does not explain
constexpr float MIN_RAMP = 2.0f;              // °C between the old readings, the half-way ones and now
constexpr float LEVEL_NOISE = 1.0f;           // °C: a reading this little below a level is at it (the sensor's wobble)
constexpr size_t REST_LAG = 1;                // at rest is judged at LAGS[REST_LAG]
constexpr float REST_RISE = 1.0f;             // °C: at most this much rise is "at rest"
constexpr uint32_t REST_S = 120;              // judged seconds at rest before the alarm can be acknowledged
constexpr uint32_t MAX_REPORT_AGE_MS = 3000;  // without a report for this long nothing is known about now
constexpr uint32_t STORE_RETRY_MS = 5000;     // a write to storage that failed is tried again after this

// A report's boiler temperature, when it has one that can be trusted: the controller's own latest sample. The
// published temperature is filtered, which turns a step of the sensor into a ramp. Fault value 2 is the sensor in its
// error state. Values 1 (a read failed lately) and 4 (the over-temperature latch) leave the newest sample good: the
// fault has to be seen after a trip too.
inline bool reading(const boiler_report::Report &report, float *celsius) {
    if (!report.hasDiagnostics || (report.diagnostics.faults & 2) != 0)
        return false;
    const float raw = report.diagnostics.rawTemperature;
    if (!std::isfinite(raw) || raw <= 0.0f)
        return false;
    *celsius = raw;
    return true;
}

// The share of the time before a report the heater was commanded on. Without diagnostics nothing says, so: all of it.
inline float commandedOn(const boiler_report::Report &report) {
    if (!report.hasDiagnostics || !std::isfinite(report.diagnostics.heaterOnFraction))
        return 1.0f;
    return std::min(std::max(report.diagnostics.heaterOnFraction, 0.0f), 1.0f);
}

// What the history says at one lag.
struct Rise {
    bool known = false;     // there are readings now and at least one from the lag back
    bool ramp = false;      // the readings half-way back lie in between, MIN_RAMP from both
    float rise = 0.0f;      // the lowest of the last NOW_S seconds minus the highest from the lag back
    float onSeconds = 0.0f; // commanded full-power seconds over lag + COAST_S, unknown seconds included
    float jumps = 0.0f;     // the part of the rise that came faster than a heater makes it: steps of the sensor
    float excess() const { return rise - jumps - DEGREES_PER_ON_SECOND * onSeconds; }
    bool heating() const { return known && ramp && excess() >= MIN_EXCESS; }
};

// What the history says up to the last whole second.
struct Evidence {
    Rise lags[LAG_COUNT];
    bool heating() const {
        for (const Rise &r : lags)
            if (r.heating())
                return true;
        return false;
    }
    // Whether the history can say if the boiler is at rest: it has readings now and from the long lag back.
    bool judged() const { return lags[REST_LAG].known; }
    // Shown not to be heating: the reading is no more than REST_RISE above any from the long lag back.
    bool atRest() const { return judged() && lags[REST_LAG].rise <= REST_RISE; }
    // The largest unexplained rise at any lag, ramp or not: how far the history is from a finding. False when no lag
    // has readings. The tests state their margins with it.
    bool excess(float *celsius) const {
        bool any = false;
        for (const Rise &r : lags) {
            if (!r.known)
                continue;
            *celsius = any ? std::max(*celsius, r.excess()) : r.excess();
            any = true;
        }
        return any;
    }
};

// The history and the rule. Not thread-safe: Monitor holds the lock.
class Detector {
  public:
    // One sensor report, in the order they arrive. True when it is the first of a new second, which is when there is
    // new evidence to ask for.
    bool add(const boiler_report::Report &report) {
        const uint32_t second = report.ms / BIN_MS;
        const uint32_t advance = started ? second - lastSecond : 0; // huge when the uptime wraps: nothing is kept
        if (!started || advance > HISTORY_S) {
            for (Bin &b : bins)
                b = Bin{};
        } else {
            for (uint32_t i = 1; i <= advance; i++)
                bin(tick + i) = Bin{};
            tick += advance;
        }
        const bool opened = !started || advance != 0;
        started = true;
        lastSecond = second;
        lastMs = report.ms;

        Bin &open = bin(tick);
        open.command = open.reported ? std::max(open.command, commandedOn(report)) : commandedOn(report);
        open.reported = true;
        float celsius;
        if (reading(report, &celsius)) {
            open.low = open.read ? std::min(open.low, celsius) : celsius;
            open.high = open.read ? std::max(open.high, celsius) : celsius;
            open.read = true;
        }
        return opened;
    }

    // Ages count back from the last whole second: the one before the newest report's.
    Evidence evidence() const {
        Evidence e;
        if (!started)
            return e;
        float now = 0.0f;
        for (size_t age = 0; age < NOW_S; age++) {
            const Bin &b = aged(age);
            if (!b.read)
                return e;
            now = age == 0 ? b.low : std::min(now, b.low);
        }
        for (size_t i = 0; i < LAG_COUNT; i++) {
            const size_t lag = LAGS[i];
            Rise &r = e.lags[i];
            float reference = 0.0f;
            for (size_t age = lag; age < HISTORY_S; age++) {
                const Bin &b = aged(age);
                if (!b.read)
                    continue;
                reference = r.known ? std::max(reference, b.high) : b.high;
                r.known = true;
            }
            if (!r.known)
                continue;
            r.rise = now - reference;
            for (size_t age = 0; age < lag + COAST_S; age++)
                r.onSeconds += aged(age).reported ? aged(age).command : 1.0f;
            r.jumps = jumpsSince(lag);
            r.ramp = true;
            for (size_t age = lag / 2; age < lag / 2 + NOW_S; age++) {
                const Bin &b = aged(age);
                r.ramp = r.ramp && b.read && b.low - reference >= MIN_RAMP && now - b.high >= MIN_RAMP;
            }
        }
        return e;
    }

    uint32_t lastReportMs() const { return lastMs; }
    bool hasReport() const { return started; }

  private:
    struct Bin {
        float low = 0.0f;      // of the readings in this second
        float high = 0.0f;     //
        float command = 0.0f;  // the highest on-fraction reported in this second
        bool read = false;     // it has a reading
        bool reported = false; // it has a report: without one the command is unknown
    };
    static constexpr size_t RING = HISTORY_S + 1; // the whole seconds and the one the newest report is in
    static_assert(LAGS[LAG_COUNT - 1] + COAST_S <= HISTORY_S && LAGS[LAG_COUNT - 1] < HISTORY_S, "the ring holds it");

    // What the reading rose faster than a heater moves it, from `lag` up to the last whole second: for each second
    // with a reading, what its lowest sample stands above the highest level reached so far, beyond
    // DEGREES_PER_ON_SECOND for each second since the reading was last at that level. The caller knows there is a
    // reading that far back.
    //
    // A second that reads below the level is not a new level: the level and its age stay, so a sample that reads low
    // earns nothing when the reading comes back, and the seconds below are allowed for like seconds without a
    // reading, since a heater could have been heating behind them. Measured from each second to the next, a low
    // sample every few seconds hid the event of 2027-01-01. A second within LEVEL_NOISE of the level is at it:
    // without that the sensor's flicker leaves the level one step above where the reading sits, the allowance grows
    // until a step of the sensor comes, and the step earns nothing.
    float jumpsSince(size_t lag) const {
        size_t levelAge = lag;
        while (levelAge + 1 < HISTORY_S && !aged(levelAge).read)
            levelAge++;
        // The highest of NOW_S seconds, as "now" is the lowest of them: one low sample at the lag is not a level.
        float level = aged(levelAge).low;
        for (size_t age = levelAge + 1; age < levelAge + NOW_S && age < HISTORY_S; age++)
            if (aged(age).read)
                level = std::max(level, aged(age).low);
        float jumps = 0.0f;
        for (size_t age = levelAge; age-- > 0;) {
            const Bin &b = aged(age);
            if (!b.read)
                continue;
            jumps += std::max(0.0f, b.low - level - DEGREES_PER_ON_SECOND * static_cast<float>(levelAge - age));
            if (b.low >= level - LEVEL_NOISE) {
                level = std::max(level, b.low);
                levelAge = age;
            }
        }
        return jumps;
    }

    Bin &bin(uint32_t at) { return bins[at % RING]; }
    const Bin &aged(size_t age) const { return bins[(tick - 1 - static_cast<uint32_t>(age)) % RING]; }

    Bin bins[RING];
    // The ring position of the newest report's second. It counts seconds of history, not uptime, so that it neither
    // wraps nor goes below the ages subtracted from it.
    uint32_t tick = 2 * RING;
    uint32_t lastSecond = 0; // the uptime second of the newest report
    uint32_t lastMs = 0;
    bool started = false;
};

// What the display can say about the alarm at a given moment.
struct Status {
    bool latched = false;        // the alarm is up: the display commands no heating
    bool canAcknowledge = false; // latched, and the boiler has been at rest for REST_S judged seconds, or is unread
    bool unread = false;         // latched, and no report has had a reading for REST_S: the boiler cannot be checked
    uint32_t waitSeconds = 0;    // until it can be, once the boiler is at rest; 0 when it is not, or when it can be now
};

// What an acknowledgement did.
enum class Ack : uint8_t {
    Cleared,          // with the boiler shown at rest
    ClearedUnchecked, // with no reading of the boiler to check
    NotLatched,
    NotAtRest, // refused: the boiler is not shown to have stopped heating
};

inline bool cleared(Ack ack) { return ack == Ack::Cleared || ack == Ack::ClearedUnchecked; }

// The alarm's state, and as a number the flight record's `alarm` column.
enum class Alarm : uint8_t {
    None = 0,
    Up = 1,
    ClearedUnchecked = 2, // acknowledged with no reading of the boiler: kept until it is raised again or a restart
};

// Why an acknowledgement was refused, for the web UI; null when it was not.
inline const char *reason(Ack ack) {
    switch (ack) {
    case Ack::NotAtRest:
        return "notAtRest";
    case Ack::NotLatched:
        return "notLatched";
    default:
        return nullptr;
    }
}

// The alarm: latched by a finding, kept until the owner acknowledges it with the boiler at rest, or with a boiler the
// display cannot read at all. Nothing else clears it: not a restart (the caller stores it), not time, not cooling.
// Fed by the comms task, asked by the tasks that draw the screen, build the status frame and handle requests.
class Monitor {
  public:
    // One sensor report, in the order they arrive. True when this report raised the alarm.
    bool add(const boiler_report::Report &report) {
        std::lock_guard<std::mutex> lock(mutex);
        float celsius;
        if (reading(report, &celsius))
            readMs = report.ms;
        if (!detector.add(report))
            return false;
        const Evidence evidence = detector.evidence();
        // A second the rule cannot judge (a report missed, a read that failed) leaves the count where it is. Starting
        // again at each one kept the alarm up for ever beside a link that stalls once a minute. The boiler cannot gain
        // on the count unseen: the first judged second after a rise is not at rest, as long as a reading from before
        // is among those it is compared with. A judged second has readings in its three newest seconds; HISTORY_S
        // later the last of them has left the history, and the count starts again.
        if (evidence.judged()) {
            const uint32_t second = report.ms / BIN_MS;
            if (!judged || second - judgedSecond >= HISTORY_S)
                restSeconds = 0;
            judged = true;
            judgedSecond = second;
            restSeconds = evidence.atRest() ? std::min(restSeconds + 1, REST_S) : 0;
        }
        if (!evidence.heating() || latched())
            return false;
        alarm_ = Alarm::Up;
        // The count is of seconds at rest since the alarm, not before it: the short lag can find a fault while the
        // long one, which "at rest" is judged by, has nothing to compare with and so has not set the count back.
        restSeconds = 0;
        return true;
    }

    // The alarm as it was stored before the display restarted, and the uptime now.
    void restore(bool latched, uint32_t nowMs) {
        std::lock_guard<std::mutex> lock(mutex);
        alarm_ = latched ? Alarm::Up : Alarm::None;
        readMs = nowMs;
    }

    // Lock-free: asked on every pass of the control loop.
    bool latched() const { return alarm_ == Alarm::Up; }
    Alarm alarm() const { return alarm_; }

    Status status(uint32_t nowMs) const {
        std::lock_guard<std::mutex> lock(mutex);
        return statusLocked(nowMs);
    }

    Ack acknowledge(uint32_t nowMs) {
        std::lock_guard<std::mutex> lock(mutex);
        if (!latched())
            return Ack::NotLatched;
        const Status s = statusLocked(nowMs);
        if (!s.canAcknowledge)
            return Ack::NotAtRest;
        // What was not checked stays on record: whoever reads a flight record from after it should know.
        alarm_ = s.unread ? Alarm::ClearedUnchecked : Alarm::None;
        return s.unread ? Ack::ClearedUnchecked : Ack::Cleared;
    }

  private:
    // Milliseconds from `thenMs` to `nowMs`, right across the uptime's wrap. A report can arrive between the caller
    // reading the clock and this taking the lock: a time up to a minute after now is now, not 49.7 days ago.
    static uint32_t since(uint32_t nowMs, uint32_t thenMs) {
        const uint32_t elapsed = nowMs - thenMs;
        return elapsed > UINT32_MAX - 60000u ? 0 : elapsed;
    }

    Status statusLocked(uint32_t nowMs) const {
        Status s;
        s.latched = latched();
        if (!s.latched)
            return s;
        // No reading for REST_S: no link, a controller that sends no diagnostics, a sensor in its error state.
        // Refusing would keep the alarm up with no way to clear it but erasing storage, and protect nothing: the
        // display could not have found the fault beside such a controller either. The caller says what is not known.
        if (since(nowMs, readMs) >= REST_S * 1000u) {
            s.canAcknowledge = s.unread = true;
            return s;
        }
        if (!detector.hasReport() || since(nowMs, detector.lastReportMs()) > MAX_REPORT_AGE_MS || restSeconds == 0)
            return s;
        s.canAcknowledge = restSeconds >= REST_S;
        s.waitSeconds = REST_S - restSeconds;
        return s;
    }

    mutable std::mutex mutex;
    Detector detector;
    std::atomic<Alarm> alarm_{Alarm::None};
    uint32_t restSeconds = 0;  // judged seconds at rest since the last one that was not, up to REST_S
    uint32_t judgedSecond = 0; // the uptime second of the last judged second
    bool judged = false;       // there has been one
    uint32_t readMs = 0;       // when a report last had a reading, or the alarm was restored if that is later
};

// What storage holds of the alarm, and when to write it. The alarm is raised and acknowledged on other tasks; the
// task that owns storage asks due() on each pass and reports what its write did.
class StoredAlarm {
  public:
    // What storage held when the display started.
    void restore(bool latched) { stored = latched; }

    // Whether to write `latched` now: storage holds something else, and a write that failed has had its wait. Times
    // are compared only while a write has failed, and as the time since it: a time that was never set, compared with a
    // signed difference, held every write back from 24.9 days of uptime to the wrap.
    bool due(bool latched, uint32_t nowMs) const {
        return latched != stored && (!failed || nowMs - failedMs >= STORE_RETRY_MS);
    }

    void wrote(bool latched, bool succeeded, uint32_t nowMs) {
        failed = !succeeded;
        failedMs = nowMs;
        if (succeeded)
            stored = latched;
    }

  private:
    bool stored = false;
    bool failed = false;   // the last write failed
    uint32_t failedMs = 0; // when it did
};

} // namespace uncommanded_heat

#endif // UNCOMMANDEDHEAT_H
