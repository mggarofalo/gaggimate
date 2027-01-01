#ifndef RADIALSHOTMODEL_H
#define RADIALSHOTMODEL_H

#include <cstddef>
#include <cstdint>
#include <initializer_list>

// The radial shot view's picture (openspec/specs/shot-view/spec.md), with no LVGL or Arduino types so native tests
// cover it down to the pixels: test/test_radial_shot.
//
// The dial is a stopwatch face. Time is the angle, clockwise from 12 o'clock, over 480 slots of 0.75 degrees. Pump flow
// and pressure are two rings filled outward from their inner radius; the plan is a dim track in the same ring. Every
// pixel of the dial has exactly one colour rule (Shot::colourAt), so a sample is painted by painting its slots and a
// full repaint is the same loop over every slot: the two cannot disagree.
namespace radial_shot {

constexpr int SIZE = 480; // the view is SIZE by SIZE pixels
constexpr int CENTRE = 240;
constexpr int SLOTS = 480;          // angular slots around the dial
constexpr int QUADRANT_SLOTS = 120; // so the four axes are slot edges
constexpr uint32_t SAMPLE_MS = 250;
constexpr int MAX_SAMPLES = 480; // 120 s; nothing is drawn past it
constexpr uint32_t BASE_PERIOD_MS = 60000;
constexpr uint32_t LONG_PERIOD_MS = 120000;
constexpr int GAP_SAMPLES = 20; // the rim track has a gap every 5 s

// Radii in pixels. Tune the look here.
constexpr int FLOW_BASE = 92;
constexpr int FLOW_PX_PER_MLS = 6;
constexpr int FLOW_MAX_MLS = 6;
constexpr int PRESSURE_BASE = 134;
constexpr int PRESSURE_PX_PER_BAR = 6;
constexpr int PRESSURE_MAX_BAR = 12;
constexpr int TRACK_INNER = 214;
constexpr int TRACK_OUTER = 222;
constexpr int PIP_INNER = 224;
constexpr int PIP_OUTER = 234;
constexpr int FLOW_TOP = FLOW_BASE + FLOW_PX_PER_MLS * FLOW_MAX_MLS;                 // 128
constexpr int PRESSURE_TOP = PRESSURE_BASE + PRESSURE_PX_PER_BAR * PRESSURE_MAX_BAR; // 206
constexpr int DIAL_INNER = FLOW_BASE - 1;                                            // the flow ring's baseline
constexpr int DIAL_OUTER = PIP_OUTER;
constexpr int CENTRE_RADIUS = 88; // the numbers and the stop control live inside it

constexpr int GHOST_MIX_PCT = 25; // how much of a ring's colour the plan track has
constexpr int MID_MIX_PCT = 34;   // the mid grey, of the text colour
constexpr int FAINT_MIX_PCT = 10; // the faint grey

constexpr size_t MAX_PLAN_PHASES = 16; // phases past this many have no plan track

enum class Controlled : uint8_t { None, Pressure, Flow };

// One phase of the profile as the dial needs it. A target that is not above zero means there is nothing to draw.
struct PlanPhase {
    uint32_t durationMs = 0;
    Controlled controlled = Controlled::None;
    float target = 0.0f;
};

// What one render pass read: the measurements, and the target applied to the quantity the phase controls.
struct Reading {
    float pressure = 0.0f; // bar
    float flow = 0.0f;     // ml/s, pump flow
    Controlled controlled = Controlled::None;
    float target = 0.0f;
};

// Slots from..to-1; empty when from >= to.
struct SlotRange {
    int from = 0;
    int to = 0;
    bool empty() const { return from >= to; }
};

// Pixels x1..x2, y1..y2 inclusive; empty when x2 < x1.
struct Box {
    int x1 = 0;
    int y1 = 0;
    int x2 = -1;
    int y2 = -1;
    bool empty() const { return x2 < x1 || y2 < y1; }
    int width() const { return empty() ? 0 : x2 - x1 + 1; }
    int height() const { return empty() ? 0 : y2 - y1 + 1; }
};

// The colours as pixel values of the buffer (RGB565 on the display; the model only copies them).
struct Palette {
    uint16_t background = 0;
    uint16_t text = 0;
    uint16_t mid = 0;
    uint16_t faint = 0;
    uint16_t pressure = 0;
    uint16_t pressureGhost = 0;
    uint16_t flow = 0;
    uint16_t flowGhost = 0;
};

// `pct` per cent of colour `a` over colour `b`, both 0xRRGGBB.
constexpr uint32_t mixRgb(uint32_t a, uint32_t b, int pct) {
    const uint32_t r = (((a >> 16) & 0xff) * pct + ((b >> 16) & 0xff) * (100 - pct) + 50) / 100;
    const uint32_t g = (((a >> 8) & 0xff) * pct + ((b >> 8) & 0xff) * (100 - pct) + 50) / 100;
    const uint32_t bl = ((a & 0xff) * pct + (b & 0xff) * (100 - pct) + 50) / 100;
    return (r << 16) | (g << 8) | bl;
}

namespace detail {

// sin(k * 0.75 degrees) * 32768 for k = 0..120, computed at compile time with only + - * /, so every compiler
// produces the same table and tests, simulator and firmware agree to the pixel.
constexpr double sine(double x) {
    const double x2 = x * x;
    double term = x;
    double sum = x;
    for (int n = 1; n <= 9; n++) {
        term *= -x2 / ((2 * n) * (2 * n + 1));
        sum += term;
    }
    return sum;
}

struct EdgeTable {
    uint16_t sin[QUADRANT_SLOTS + 1];
    constexpr EdgeTable() : sin() {
        for (int k = 0; k <= QUADRANT_SLOTS; k++) {
            const double angle = k * (3.14159265358979323846 / 2 / QUADRANT_SLOTS);
            sin[k] = static_cast<uint16_t>(sine(angle) * 32768.0 + 0.5);
        }
    }
};

inline constexpr EdgeTable EDGES{};

constexpr int32_t square(int32_t v) { return v * v; }

} // namespace detail

// The slot of the pixel whose centre is (dx2 / 2, dy2 / 2) from the dial's centre. Both are odd (2 * offset + 1), so
// a pixel is never on an axis, and every pixel has exactly one slot.
inline int slotOf(int dx2, int dy2) {
    // Turn the pixel into the first quadrant: u along the quadrant's first axis, w along its second.
    int quadrant, u, w;
    if (dx2 > 0 && dy2 < 0) {
        quadrant = 0, u = -dy2, w = dx2;
    } else if (dx2 > 0) {
        quadrant = 1, u = dx2, w = dy2;
    } else if (dy2 > 0) {
        quadrant = 2, u = dy2, w = -dx2;
    } else {
        quadrant = 3, u = -dx2, w = -dy2;
    }
    // The last edge the pixel is at or past: edge k is at k * 0.75 degrees from the first axis.
    int low = 0, high = QUADRANT_SLOTS - 1;
    while (low < high) {
        const int k = (low + high + 1) / 2;
        const int32_t cross =
            static_cast<int32_t>(w) * detail::EDGES.sin[QUADRANT_SLOTS - k] - static_cast<int32_t>(u) * detail::EDGES.sin[k];
        if (cross >= 0)
            low = k;
        else
            high = k - 1;
    }
    return quadrant * QUADRANT_SLOTS + low;
}

// The smallest box that holds every dial pixel of the slots, with a pixel to spare on each side.
inline Box boxOfSlots(SlotRange range) {
    Box box;
    if (range.empty())
        return box;
    if (range.from < 0)
        range.from = 0;
    if (range.to > SLOTS)
        range.to = SLOTS;
    int minX = SIZE, minY = SIZE, maxX = -1, maxY = -1;
    // A ring segment's extremes are at its two edges or where it crosses an axis, and axes are slot edges, so the
    // corners of every edge in the range bound it.
    for (int edge = range.from; edge <= range.to; edge++) {
        const int quadrant = (edge / QUADRANT_SLOTS) % 4;
        const int k = edge % QUADRANT_SLOTS;
        for (const int radius : {DIAL_INNER, DIAL_OUTER}) {
            const int u = static_cast<int>((static_cast<int32_t>(radius) * detail::EDGES.sin[QUADRANT_SLOTS - k]) >> 15);
            const int w = static_cast<int>((static_cast<int32_t>(radius) * detail::EDGES.sin[k]) >> 15);
            int dx, dy;
            if (quadrant == 0)
                dx = w, dy = -u;
            else if (quadrant == 1)
                dx = u, dy = w;
            else if (quadrant == 2)
                dx = -w, dy = u;
            else
                dx = -u, dy = -w;
            const int x = CENTRE + dx, y = CENTRE + dy;
            minX = x < minX ? x : minX;
            maxX = x > maxX ? x : maxX;
            minY = y < minY ? y : minY;
            maxY = y > maxY ? y : maxY;
        }
    }
    // The corners were rounded toward the centre; two pixels cover the rounding and the pixel the corner is in.
    box.x1 = minX - 2 < 0 ? 0 : minX - 2;
    box.y1 = minY - 2 < 0 ? 0 : minY - 2;
    box.x2 = maxX + 2 > SIZE - 1 ? SIZE - 1 : maxX + 2;
    box.y2 = maxY + 2 > SIZE - 1 ? SIZE - 1 : maxY + 2;
    return box;
}

// One shot: its samples, its plan, and the rule for every pixel of the dial.
class Shot {
  public:
    // A new shot with this plan. Everything is redrawn.
    SlotRange start(const PlanPhase *phases, size_t phaseCount) {
        for (auto &cell : cells)
            cell = Cell{};
        planPhases = phaseCount > MAX_PLAN_PHASES ? MAX_PLAN_PHASES : phaseCount;
        uint32_t total = 0;
        for (size_t i = 0; i < planPhases; i++) {
            plan[i] = phases[i];
            total += plan[i].durationMs;
        }
        recorded = 0;
        measured = 0;
        period = total > BASE_PERIOD_MS ? LONG_PERIOD_MS : BASE_PERIOD_MS;
        active = true;
        phase = 0;
        phaseStartMs = 0;
        peak = 0.0f;
        flowSum = 0.0f;
        layPlanAhead();
        cells[0].flags |= PHASE_START;
        return all();
    }

    // The profile moved to phase `index`, which began `startedMs` into the shot: the plan ahead moves with it. Only the
    // dial from the head to where the old or the new plan ends is redrawn.
    SlotRange phaseChanged(size_t index, uint32_t startedMs) {
        if (!active)
            return {};
        const int before = aheadExtent();
        phase = index;
        phaseStartMs = startedMs;
        layPlanAhead();
        const uint32_t began = startedMs / SAMPLE_MS;
        if (began < static_cast<uint32_t>(MAX_SAMPLES))
            cells[began].flags |= PHASE_START;
        const int after = aheadExtent();
        const int first = began < static_cast<uint32_t>(recorded) ? static_cast<int>(began) : recorded;
        return onDial(first, before > after ? before : after);
    }

    // Records every sample that has ended by `elapsedMs` and is not recorded yet, all with this reading, so a late
    // pass cannot stretch or shorten the trace. Returns what to redraw. Past the dial's 120 s nothing more is drawn,
    // but the peak and the average still follow the shot.
    SlotRange record(uint32_t elapsedMs, const Reading &reading) {
        if (!active)
            return {};
        const uint32_t ended = elapsedMs / SAMPLE_MS;
        if (ended <= measured)
            return {};
        if (reading.pressure > peak)
            peak = reading.pressure;
        if (reading.flow > 0.0f)
            flowSum += reading.flow * static_cast<float>(ended - measured);
        measured = ended;
        const int target = ended > static_cast<uint32_t>(MAX_SAMPLES) ? MAX_SAMPLES : static_cast<int>(ended);
        if (target <= recorded)
            return {};
        const bool rescale = period == BASE_PERIOD_MS && target > static_cast<int>(BASE_PERIOD_MS / SAMPLE_MS);
        if (rescale)
            period = LONG_PERIOD_MS;
        const int first = recorded;
        for (; recorded < target; recorded++) {
            Cell &cell = cells[recorded];
            cell.flow = radius(FLOW_BASE, FLOW_PX_PER_MLS, FLOW_MAX_MLS, reading.flow);
            cell.pressure = radius(PRESSURE_BASE, PRESSURE_PX_PER_BAR, PRESSURE_MAX_BAR, reading.pressure);
            cell.flowTarget = reading.controlled == Controlled::Flow ? targetRadius(Controlled::Flow, reading.target) : 0;
            cell.pressureTarget =
                reading.controlled == Controlled::Pressure ? targetRadius(Controlled::Pressure, reading.target) : 0;
            cell.flags &= static_cast<uint8_t>(~PHASE_PLANNED); // a phase planned here did not begin here
        }
        if (plannedEnd < recorded)
            plannedEnd = recorded;
        return rescale ? all() : onDial(first, recorded);
    }

    // The shot ended: the plan ahead of the head goes, the rest stays as it is.
    SlotRange finish() {
        if (!active)
            return {};
        active = false;
        const int before = aheadExtent();
        for (int i = recorded; i < MAX_SAMPLES; i++)
            cells[i] = Cell{};
        plannedEnd = recorded;
        return onDial(recorded, before);
    }

    bool running() const { return active; }
    int samples() const { return recorded; }
    uint32_t periodMs() const { return period; }
    int slotsPerSample() const { return period == BASE_PERIOD_MS ? 2 : 1; }
    size_t phaseIndex() const { return phase; }
    float peakPressure() const { return peak; }
    float averageFlow() const { return measured > 0 ? flowSum / static_cast<float>(measured) : 0.0f; }

    // The colour of a dial pixel in `slot` at distance r from the centre, given as (4 r)^2. Only for
    // DIAL_INNER <= r < DIAL_OUTER.
    uint16_t colourAt(int slot, int32_t q, const Palette &palette) const {
        using detail::square;
        const int per = slotsPerSample();
        const int index = slot / per;
        const Cell &cell = cells[index];
        const bool have = index < recorded;
        if (q < square(4 * FLOW_BASE))
            return palette.faint;
        if (q < square(4 * FLOW_TOP)) {
            if (have && q < square(cell.flow))
                return palette.flow;
            return q < square(cell.flowTarget) ? palette.flowGhost : palette.background;
        }
        if (q < square(4 * (PRESSURE_BASE - 1)))
            return palette.background;
        if (q < square(4 * PRESSURE_BASE))
            return palette.faint;
        if (q < square(4 * PRESSURE_TOP)) {
            if (have && q < square(cell.pressure))
                return palette.pressure;
            return q < square(cell.pressureTarget) ? palette.pressureGhost : palette.background;
        }
        if (q < square(4 * TRACK_INNER))
            return palette.background;
        if (q < square(4 * TRACK_OUTER)) {
            if (slot % (GAP_SAMPLES * per) == 0)
                return palette.background;
            if (have)
                return palette.text;
            return index < plannedEnd ? palette.mid : palette.faint;
        }
        if (q < square(4 * PIP_INNER))
            return palette.background;
        if (slot % per != 0)
            return palette.background;
        if ((cell.flags & PHASE_START) != 0)
            return have ? palette.text : palette.mid; // a phase that began in a sample the head has not passed yet
        return (cell.flags & PHASE_PLANNED) != 0 && !have ? palette.mid : palette.background;
    }

  private:
    static constexpr uint8_t PHASE_START = 1;   // a phase began in this sample
    static constexpr uint8_t PHASE_PLANNED = 2; // a later phase is planned to begin in it

    // Radii are kept in quarter pixels; 0 means nothing to draw. A recorded sample holds what was measured and the
    // target applied; a sample ahead of the head holds the plan.
    struct Cell {
        uint16_t flow = 0;
        uint16_t pressure = 0;
        uint16_t flowTarget = 0;
        uint16_t pressureTarget = 0;
        uint8_t flags = 0;
    };

    static SlotRange all() { return {0, SLOTS}; }

    // The slots of samples from..to-1 on the current dial, which may end before the samples do.
    SlotRange onDial(int from, int to) const {
        const int per = slotsPerSample();
        return {from * per, to * per > SLOTS ? SLOTS : to * per};
    }

    // One past the last sample ahead of the head that has anything drawn in it: the plan's end, or a pip past it.
    int aheadExtent() const {
        int extent = plannedEnd > recorded ? plannedEnd : recorded;
        for (int i = MAX_SAMPLES - 1; i >= extent; i--) {
            const Cell &cell = cells[i];
            if (cell.flags != 0 || cell.flowTarget != 0 || cell.pressureTarget != 0)
                return i + 1;
        }
        return extent;
    }

    static uint16_t radius(int base, int pxPerUnit, int max, float value) {
        if (!(value > 0.0f)) // also a value that is not a number
            return 0;
        if (value > static_cast<float>(max))
            value = static_cast<float>(max);
        return static_cast<uint16_t>(4 * base + static_cast<int>(value * static_cast<float>(4 * pxPerUnit) + 0.5f));
    }

    static uint16_t targetRadius(Controlled controlled, float target) {
        if (controlled == Controlled::Pressure)
            return radius(PRESSURE_BASE, PRESSURE_PX_PER_BAR, PRESSURE_MAX_BAR, target);
        if (controlled == Controlled::Flow)
            return radius(FLOW_BASE, FLOW_PX_PER_MLS, FLOW_MAX_MLS, target);
        return 0;
    }

    // Writes the plan into the samples ahead of the head: the current phase from where it really began, each later
    // phase after the maximum durations before it.
    void layPlanAhead() {
        for (int i = recorded; i < MAX_SAMPLES; i++)
            cells[i] = Cell{};
        uint32_t begins = phaseStartMs;
        for (size_t k = phase; k < planPhases; k++) {
            const uint32_t ends = begins + plan[k].durationMs;
            int from = static_cast<int>(begins / SAMPLE_MS);
            if (k > phase && from >= recorded && from < MAX_SAMPLES)
                cells[from].flags |= PHASE_PLANNED;
            if (from < recorded)
                from = recorded;
            const uint32_t last = ends / SAMPLE_MS;
            const int to = last > static_cast<uint32_t>(MAX_SAMPLES) ? MAX_SAMPLES : static_cast<int>(last);
            const uint16_t target = targetRadius(plan[k].controlled, plan[k].target);
            for (int i = from; i < to; i++) {
                if (plan[k].controlled == Controlled::Pressure)
                    cells[i].pressureTarget = target;
                else if (plan[k].controlled == Controlled::Flow)
                    cells[i].flowTarget = target;
            }
            begins = ends;
        }
        const uint32_t end = phase < planPhases ? begins / SAMPLE_MS : 0;
        plannedEnd = end > static_cast<uint32_t>(MAX_SAMPLES) ? MAX_SAMPLES : static_cast<int>(end);
        if (plannedEnd < recorded)
            plannedEnd = recorded;
    }

    Cell cells[MAX_SAMPLES];
    PlanPhase plan[MAX_PLAN_PHASES];
    size_t planPhases = 0;
    size_t phase = 0;
    uint32_t phaseStartMs = 0;
    uint32_t period = BASE_PERIOD_MS;
    int recorded = 0;      // samples recorded; the head is after the last of them
    uint32_t measured = 0; // samples the peak and the average cover: the same, and those past the dial's end
    int plannedEnd = 0;    // samples below this index are inside the plan
    bool active = false;
    float peak = 0.0f;
    float flowSum = 0.0f;
};

// Fills the whole buffer (SIZE * SIZE pixels) with one colour: the centre and the corners, which paint() leaves alone.
inline void fill(uint16_t *buffer, uint16_t colour) {
    for (int i = 0; i < SIZE * SIZE; i++)
        buffer[i] = colour;
}

namespace detail {

// Gives every dial pixel of the slots its colour and returns the box it looked through.
inline Box paintSlots(uint16_t *buffer, const Shot &shot, const Palette &palette, SlotRange slots) {
    const Box box = boxOfSlots(slots);
    const int32_t inner = 4 * DIAL_INNER * DIAL_INNER;
    const int32_t outer = 4 * DIAL_OUTER * DIAL_OUTER;
    for (int y = box.y1; y <= box.y2; y++) {
        const int dy2 = 2 * (y - CENTRE) + 1;
        uint16_t *row = buffer + y * SIZE;
        for (int x = box.x1; x <= box.x2; x++) {
            const int dx2 = 2 * (x - CENTRE) + 1;
            const int32_t d2 = dx2 * dx2 + dy2 * dy2; // (2 r)^2
            if (d2 < inner || d2 >= outer)
                continue;
            const int slot = slotOf(dx2, dy2);
            if (slot >= slots.from && slot < slots.to)
                row[x] = shot.colourAt(slot, 4 * d2, palette);
        }
    }
    return box;
}

} // namespace detail

// Gives every dial pixel of the slots its colour, and touches nothing else: not the other slots, not the centre. The
// slots are painted a quadrant at a time, because the box of a range that crosses an axis holds most of the dial;
// `painted` is called with the box of each part, which is what has to reach the screen.
template <typename Painted>
void paint(uint16_t *buffer, const Shot &shot, const Palette &palette, SlotRange slots, Painted painted) {
    if (slots.from < 0)
        slots.from = 0;
    if (slots.to > SLOTS)
        slots.to = SLOTS;
    while (!slots.empty()) {
        const int quadrantEnd = (slots.from / QUADRANT_SLOTS + 1) * QUADRANT_SLOTS;
        const SlotRange part{slots.from, slots.to < quadrantEnd ? slots.to : quadrantEnd};
        painted(detail::paintSlots(buffer, shot, palette, part));
        slots.from = part.to;
    }
}

inline void paint(uint16_t *buffer, const Shot &shot, const Palette &palette, SlotRange slots) {
    paint(buffer, shot, palette, slots, [](const Box &) {});
}

// The numbers in the centre, written without printf: the UI task's stack is small and these run on every pass.

// "9.0" for 9.04, "12.5" for 12.46; nothing below 0.0 or above 99.9. `out` holds at least 5 characters.
inline void formatTenths(float value, char *out) {
    int tenths = value > 0.0f ? static_cast<int>(value * 10.0f + 0.5f) : 0; // also a value that is not a number
    if (tenths > 999)
        tenths = 999;
    if (tenths >= 100)
        *out++ = static_cast<char>('0' + tenths / 100);
    *out++ = static_cast<char>('0' + tenths / 10 % 10);
    *out++ = '.';
    *out++ = static_cast<char>('0' + tenths % 10);
    *out = 0;
}

// "0:24" for 24,900 ms, "1:05" for 65 s; it stops at "99:59". `out` holds at least 6 characters.
inline void formatClock(uint32_t elapsedMs, char *out) {
    uint32_t seconds = elapsedMs / 1000;
    if (seconds > 99 * 60 + 59)
        seconds = 99 * 60 + 59;
    const uint32_t minutes = seconds / 60;
    if (minutes >= 10)
        *out++ = static_cast<char>('0' + minutes / 10);
    *out++ = static_cast<char>('0' + minutes % 10);
    *out++ = ':';
    *out++ = static_cast<char>('0' + seconds % 60 / 10);
    *out++ = static_cast<char>('0' + seconds % 10);
    *out = 0;
}

// A puck that is not there: pressure and flow that follow the applied target with a short lag, as the simulator's
// controller does. The tests script their shots with it, and a bench build (GM_SHOT_VIEW_DEMO) shows it in place of
// the measurements of a machine that cannot pull a shot.
class ScriptedPuck {
  public:
    Reading step(Controlled controlled, float target, uint32_t elapsedMs) {
        const float dt = static_cast<float>(elapsedMs - lastMs);
        lastMs = elapsedMs;
        float pressureGoal = 9.0f, flowGoal = 2.0f; // a pump driven by a percentage
        if (controlled == Controlled::Pressure) {
            pressureGoal = target;
            flowGoal = 4.0f - 0.3f * pressure;
            if (flowGoal < 0.5f)
                flowGoal = 0.5f;
        } else if (controlled == Controlled::Flow) {
            flowGoal = target;
            pressureGoal = 4.0f * target > 11.0f ? 11.0f : 4.0f * target;
        }
        const float gain = dt / (LAG_MS + dt);
        pressure += (pressureGoal - pressure) * gain;
        flow += (flowGoal - flow) * gain;
        Reading reading;
        reading.pressure = pressure;
        reading.flow = flow;
        reading.controlled = controlled;
        reading.target = target;
        return reading;
    }

    void reset() { *this = ScriptedPuck{}; }

  private:
    static constexpr float LAG_MS = 400.0f;
    float pressure = 0.0f;
    float flow = 0.0f;
    uint32_t lastMs = 0;
};

} // namespace radial_shot

#endif // RADIALSHOTMODEL_H
