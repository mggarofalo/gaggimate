#ifndef RADIALSHOTPAINT_H
#define RADIALSHOTPAINT_H

#include "RadialShotModel.h"

#include <cstdint>
#include <initializer_list>

// The shot view's picture (openspec/specs/shot-view/spec.md): what every pixel of the 480x480 buffer is, for a shot
// (RadialShotModel.h) in one of the two views. No LVGL or Arduino types, so native tests cover it down to the pixels:
// test/test_radial_shot.
//
// The ring is open: 300 degrees from 7 o'clock, clockwise, to 5 o'clock, in 400 slots of 0.75 degrees. describe()
// works out what each slot shows (a Slot, 14 bytes) and how far the weight has filled the centre (a Face). The colour
// of a pixel is a function of its slot's description and its radius, so repaint() paints only the slots whose
// description changed, and that is the same picture as painting everything.
namespace radial_shot {

constexpr int SIZE = 480; // the view is SIZE by SIZE pixels
constexpr int CENTRE = 240;
constexpr int FULL_SLOTS = 480;     // slots in a whole turn
constexpr int QUADRANT_SLOTS = 120; // so the four axes are slot edges
constexpr int RING_SLOTS = 400;     // the open ring
constexpr int RING_FIRST = 280;     // the ring's first slot, counted clockwise from 12 o'clock: 7 o'clock

// Radii in pixels, outside in. Tune the look here.
constexpr int PANEL_RADIUS = 240;  // black outside it: the panel is round
constexpr int RIM_OUTER_Q = 954;   // 238.5, in quarter pixels
constexpr int RIM_INNER = 226;     // the time band, on the dial
constexpr int PRESSURE_TOP = 218;  // full scale
constexpr int PRESSURE_BASE = 170; // zero
constexpr int FLOW_TOP = 162;
constexpr int FLOW_BASE = 114;
constexpr int DISC = 111;             // the centre, where the weight fills
constexpr int GLANCE_RIM_INNER = 213; // the glance view's wider time band
constexpr int GLANCE_DISC = 205;
constexpr int BAND_BELOW = 2;               // the zero line's thickness
constexpr int BAND_ABOVE = 5;               // room above full scale: 3 px for a reading over the top, then a hairline
constexpr int MIN_READING = 3;              // a reading of zero still shows this much edge
constexpr int EDGE = 3;                     // the bright edge along a reading
constexpr int MISSED = 3;                   // a target this far from the reading is drawn behind the hand
constexpr int DASH_SLOTS = 3;               // a target is this many slots on, this many off
constexpr float OVER_SCALE = 1.02f;         // a reading is drawn to this much of the band at most
constexpr int STOP_X2 = 480, STOP_Y2 = 824; // the stop control's centre, doubled: (239.5, 411.5)
constexpr int STOP_RADIUS = 30;
constexpr int STOP_SQUARE = 11; // half the side of its square
constexpr int DOTS_Y2 = 926;    // the page dots' centre row, doubled: 462.5
constexpr int DOT_STEP2 = 14;   // each dot is this far from the middle, doubled: 7
constexpr int DOT_RADIUS = 3;

// How much of the first colour each mixed colour has, per cent.
constexpr int DONE_ODD_PCT = 84, PLANNED_PCT = 50, PLANNED_ODD_PCT = 40, CAPPED_PCT = 28, CAPPED_ODD_PCT = 22;
constexpr int FAINT_PCT = 16, HAIRLINE_PCT = 11, SEPARATOR_PCT = 32, SOFT_PCT = 62;
constexpr int PRESSURE_FILL_PCT = 50, FLOW_FILL_PCT = 42, PRESSURE_PLAN_PCT = 55, FLOW_PLAN_PCT = 65, INSIDE_PCT = 75;
constexpr int CUP_TOP_PCT = 55, CUP_EDGE_PCT = 82, STOP_FILL_PCT = 10, STOP_BORDER_PCT = 45, DOT_OFF_PCT = 30;

// `pct` per cent of colour `a` over colour `b`, both 0xRRGGBB.
constexpr uint32_t mixRgb(uint32_t a, uint32_t b, int pct) {
    const uint32_t r = (((a >> 16) & 0xff) * pct + ((b >> 16) & 0xff) * (100 - pct) + 50) / 100;
    const uint32_t g = (((a >> 8) & 0xff) * pct + ((b >> 8) & 0xff) * (100 - pct) + 50) / 100;
    const uint32_t bl = ((a & 0xff) * pct + (b & 0xff) * (100 - pct) + 50) / 100;
    return (r << 16) | (g << 8) | bl;
}

// What a slot of the time band shows.
enum Track : uint8_t {
    TRACK_GAP,         // between two 10 s segments
    TRACK_DONE,        // time that has passed
    TRACK_DONE_ODD,    // the same, in every second phase
    TRACK_PLANNED,     // time the plan still allows
    TRACK_PLANNED_ODD, //
    TRACK_CAPPED,      // the same, when weight will probably end the shot first
    TRACK_CAPPED_ODD,  //
    TRACK_BEYOND,      // past the plan
    TRACK_COUNT
};

// The colours as pixel values of the buffer (RGB565 on the display; the painter only copies them).
struct Palette {
    uint16_t background = 0, black = 0, text = 0, faint = 0, hairline = 0, separator = 0;
    uint16_t track[TRACK_COUNT] = {};
    uint16_t pressure = 0, pressureFill = 0, pressurePlan = 0, pressureInside = 0;
    uint16_t flow = 0, flowFill = 0, flowPlan = 0, flowInside = 0;
    uint16_t coffee = 0, cupTop = 0, cupEdge = 0;
    uint16_t stopFill = 0, stopBorder = 0, dotOff = 0;
};

// The colours a palette is mixed from, 0xRRGGBB.
struct Theme {
    uint32_t background, text, pressure, flow, coffee, crema;
};

template <typename ToPixel> Palette makePalette(const Theme &theme, ToPixel toPixel) {
    const uint32_t bg = theme.background, text = theme.text;
    const uint32_t pressureFill = mixRgb(theme.pressure, bg, PRESSURE_FILL_PCT);
    const uint32_t flowFill = mixRgb(theme.flow, bg, FLOW_FILL_PCT);
    Palette p;
    p.background = toPixel(bg);
    p.black = toPixel(0x000000);
    p.text = toPixel(text);
    p.faint = toPixel(mixRgb(text, bg, FAINT_PCT));
    p.hairline = toPixel(mixRgb(text, bg, HAIRLINE_PCT));
    p.separator = toPixel(mixRgb(text, bg, SEPARATOR_PCT));
    p.track[TRACK_GAP] = p.background;
    p.track[TRACK_DONE] = p.text;
    p.track[TRACK_DONE_ODD] = toPixel(mixRgb(text, bg, DONE_ODD_PCT));
    p.track[TRACK_PLANNED] = toPixel(mixRgb(text, bg, PLANNED_PCT));
    p.track[TRACK_PLANNED_ODD] = toPixel(mixRgb(text, bg, PLANNED_ODD_PCT));
    p.track[TRACK_CAPPED] = toPixel(mixRgb(text, bg, CAPPED_PCT));
    p.track[TRACK_CAPPED_ODD] = toPixel(mixRgb(text, bg, CAPPED_ODD_PCT));
    p.track[TRACK_BEYOND] = p.faint;
    p.pressure = toPixel(theme.pressure);
    p.pressureFill = toPixel(pressureFill);
    p.pressurePlan = toPixel(mixRgb(theme.pressure, text, PRESSURE_PLAN_PCT));
    p.pressureInside = toPixel(mixRgb(bg, pressureFill, INSIDE_PCT));
    p.flow = toPixel(theme.flow);
    p.flowFill = toPixel(flowFill);
    p.flowPlan = toPixel(mixRgb(theme.flow, bg, FLOW_PLAN_PCT));
    p.flowInside = toPixel(mixRgb(bg, flowFill, INSIDE_PCT));
    p.coffee = toPixel(theme.coffee);
    p.cupTop = toPixel(mixRgb(theme.coffee, theme.crema, CUP_TOP_PCT));
    p.cupEdge = toPixel(mixRgb(theme.coffee, text, CUP_EDGE_PCT));
    p.stopFill = toPixel(mixRgb(text, bg, STOP_FILL_PCT));
    p.stopBorder = toPixel(mixRgb(text, bg, STOP_BORDER_PCT));
    p.dotOff = toPixel(mixRgb(text, bg, DOT_OFF_PCT));
    return p;
}

enum : uint8_t {
    SLOT_BEHIND = 1,      // the shot has passed it: it has readings
    SLOT_AHEAD = 2,       // the plan reaches it
    SLOT_PHASE_START = 4, // a phase starts in it
    SLOT_HAND = 8,        // now
};

// One band of a slot, as radii in quarter pixels; 0 for none.
struct BandSlot {
    uint16_t reading = 0; // how far the fill reaches
    uint16_t edge = 0;    // where its bright edge starts: low enough to meet the slots beside it
    uint16_t target = 0;  // where the dashes are
    bool operator==(const BandSlot &o) const { return reading == o.reading && edge == o.edge && target == o.target; }
};

struct Slot {
    BandSlot pressure, flow;
    uint8_t track = TRACK_BEYOND;
    uint8_t flags = 0;
    bool operator==(const Slot &o) const {
        return pressure == o.pressure && flow == o.flow && track == o.track && flags == o.flags;
    }
};

// Everything the picture depends on.
struct Face {
    View view = View::Dial;
    bool running = false;   // the stop control has its square
    bool cup = false;       // the centre is the weight's cup
    int16_t fillRow = SIZE; // the first row the weight has filled; SIZE for none
    Slot slots[RING_SLOTS];
};

// Pixels x1..x2, y1..y2 inclusive; empty when x2 < x1.
struct Box {
    int x1 = 0, y1 = 0, x2 = -1, y2 = -1;
    bool empty() const { return x2 < x1 || y2 < y1; }
    int width() const { return empty() ? 0 : x2 - x1 + 1; }
    int height() const { return empty() ? 0 : y2 - y1 + 1; }
};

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
constexpr int discOf(View view) { return view == View::Dial ? DISC : GLANCE_DISC; }
// The ring's pixels start here: the flow band's zero line on the dial, the time band on the glance view.
constexpr int ringInnerOf(View view) { return view == View::Dial ? FLOW_BASE - BAND_BELOW : GLANCE_RIM_INNER; }

// The slot, counted clockwise from 12 o'clock, of the pixel whose centre is (dx2 / 2, dy2 / 2) from the centre. Both
// are odd (2 * offset + 1), so a pixel is never on an axis, and every pixel has exactly one slot.
inline int fullSlotOf(int dx2, int dy2) {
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
        const int32_t cross = static_cast<int32_t>(w) * EDGES.sin[QUADRANT_SLOTS - k] - static_cast<int32_t>(u) * EDGES.sin[k];
        if (cross >= 0)
            low = k;
        else
            high = k - 1;
    }
    return quadrant * QUADRANT_SLOTS + low;
}

} // namespace detail

// The ring slot of that pixel, or -1 in the gap at the bottom.
inline int slotOf(int dx2, int dy2) {
    const int full = detail::fullSlotOf(dx2, dy2);
    const int slot = full >= RING_FIRST ? full - RING_FIRST : full + FULL_SLOTS - RING_FIRST;
    return slot < RING_SLOTS ? slot : -1;
}

namespace detail {

// A value on the scale as a radius in a band, in quarter pixels.
inline uint16_t radiusQ(int base, int top, float value, int scaleTop) {
    float part = value / static_cast<float>(scaleTop);
    part = part < 0.0f ? 0.0f : part > OVER_SCALE ? OVER_SCALE : part;
    return static_cast<uint16_t>(static_cast<float>(4 * base) + part * static_cast<float>(4 * (top - base)) + 0.5f);
}

inline uint16_t least(uint16_t a, uint16_t b) { return a < b ? a : b; }

} // namespace detail

// What `view` shows of the shot now.
inline void describe(const Shot &shot, View view, Face &face) {
    const bool dial = view == View::Dial;
    const bool running = shot.running();
    const int disc = detail::discOf(view);
    face.view = view;
    face.running = running;
    face.cup = shot.endsOnWeight();
    // A row is filled when its pixels' centres are at or under the level, which is 239.5 + disc at empty and
    // 239.5 - disc at full.
    const int32_t fill = static_cast<int32_t>(shot.weightPermille());
    const int32_t level = 239500 + disc * 1000 - fill * 2 * disc; // thousandths of a pixel
    face.fillRow = static_cast<int16_t>(fill == 0 ? SIZE : (level + 999) / 1000);

    const float span = static_cast<float>(shot.spanMs());
    const float now = static_cast<float>(shot.pictureMs());
    const float planEnd = static_cast<float>(shot.planEndMs());
    const int last = shot.samples() - 1;
    const int hand = !running                                                     ? -9
                     : static_cast<int>(now / span * RING_SLOTS) < RING_SLOTS - 2 ? static_cast<int>(now / span * RING_SLOTS)
                                                                                  : RING_SLOTS - 2;
    const float perSegment = static_cast<float>(RING_SLOTS) * static_cast<float>(SEGMENT_MS) / span; // slots in 10 s
    const float halfGap = perSegment >= 12.0f ? 1.5f : 0.5f; // a gap of three slots, or one when segments are narrow
    const uint32_t wipe = shot.wipePermille();
    const bool capped = shot.endsOnWeight();

    for (int k = 0; k < RING_SLOTS; k++) {
        Slot slot;
        const float middle = (static_cast<float>(k) + 0.5f) * span / RING_SLOTS; // the slot's time, ms
        const bool behind = last >= 0 && middle <= now;
        const bool ahead = !behind && running && middle <= planEnd;
        const bool odd = shot.phaseAt(static_cast<uint32_t>(middle)) % 2 == 1;
        slot.track = behind  ? (odd ? TRACK_DONE_ODD : TRACK_DONE)
                     : ahead ? (capped ? (odd ? TRACK_CAPPED_ODD : TRACK_CAPPED) : (odd ? TRACK_PLANNED_ODD : TRACK_PLANNED))
                             : TRACK_BEYOND;
        const float centre = static_cast<float>(k) + 0.5f;
        const int boundary = static_cast<int>(centre / perSegment + 0.5f);            // the nearest 10 s boundary
        const float offBoundary = centre - static_cast<float>(boundary) * perSegment; // slots from it
        if (boundary >= 1 && static_cast<float>(boundary) * SEGMENT_MS < span - 0.5f && offBoundary < halfGap &&
            offBoundary >= -halfGap)
            slot.track = TRACK_GAP;
        if (k == hand || k == hand + 1)
            slot.flags |= SLOT_HAND;
        if (dial && behind) {
            // While the wipe runs, the slots ahead of it are still drawn to the scale's top before it grew.
            const bool wiped =
                wipe >= 1000 || hand <= 0 || static_cast<uint32_t>(k) * 1000u <= wipe * static_cast<uint32_t>(hand);
            const int top = wiped ? shot.top() : shot.topBefore();
            // A slot between two samples takes a value on the straight line between them.
            const float at = middle / SAMPLE_MS - 0.5f;
            int before = static_cast<int>(at < 0.0f ? 0.0f : at);
            before = before > last ? last : before;
            const int after = before + 1 > last ? last : before + 1;
            float part = at - static_cast<float>(before);
            part = part < 0.0f ? 0.0f : part > 1.0f ? 1.0f : part;
            const Shot::Sample &a = shot.sample(before), &b = shot.sample(after);
            const float pressure =
                (static_cast<float>(a.pressure) + (static_cast<float>(b.pressure) - a.pressure) * part) / 100.0f;
            const float flow = (static_cast<float>(a.flow) + (static_cast<float>(b.flow) - a.flow) * part) / 100.0f;
            slot.flags |= SLOT_BEHIND;
            slot.pressure.reading = detail::radiusQ(PRESSURE_BASE, PRESSURE_TOP, pressure, top);
            slot.flow.reading = detail::radiusQ(FLOW_BASE, FLOW_TOP, flow, top);
            const uint16_t leastPressure = 4 * (PRESSURE_BASE + MIN_READING), leastFlow = 4 * (FLOW_BASE + MIN_READING);
            slot.pressure.reading = slot.pressure.reading < leastPressure ? leastPressure : slot.pressure.reading;
            slot.flow.reading = slot.flow.reading < leastFlow ? leastFlow : slot.flow.reading;
            if (b.target > 0 && b.controlled == Controlled::Pressure)
                slot.pressure.target = detail::radiusQ(PRESSURE_BASE, PRESSURE_TOP, static_cast<float>(b.target) / 100.0f, top);
            else if (b.target > 0 && b.controlled == Controlled::Flow)
                slot.flow.target = detail::radiusQ(FLOW_BASE, FLOW_TOP, static_cast<float>(b.target) / 100.0f, top);
        } else if (dial && ahead) {
            Controlled controlled = Controlled::None;
            const float target = shot.plannedTarget(static_cast<uint32_t>(middle), controlled);
            slot.flags |= SLOT_AHEAD;
            if (target > 0.0f && controlled == Controlled::Pressure)
                slot.pressure.target = detail::radiusQ(PRESSURE_BASE, PRESSURE_TOP, target, shot.top());
            else if (target > 0.0f && controlled == Controlled::Flow)
                slot.flow.target = detail::radiusQ(FLOW_BASE, FLOW_TOP, target, shot.top());
        }
        face.slots[k] = slot;
    }
    if (!dial)
        return;
    // A thin line across both bands where a phase starts.
    for (size_t i = 0; i < shot.phaseCount(); i++) {
        const Shot::Phase &phase = shot.phase(i);
        if (phase.startMs == 0 || phase.startMs >= shot.spanMs() || !(phase.begun || running))
            continue;
        const int k = static_cast<int>(static_cast<float>(phase.startMs) / span * RING_SLOTS);
        face.slots[k < RING_SLOTS ? k : RING_SLOTS - 1].flags |= SLOT_PHASE_START;
    }
    // Each trace's bright edge reaches down to its lower neighbour, so a steep rise is a line and not a staircase of
    // dots.
    for (int k = 0; k < RING_SLOTS; k++) {
        Slot &slot = face.slots[k];
        if (!(slot.flags & SLOT_BEHIND))
            continue;
        uint16_t pressure = slot.pressure.reading, flow = slot.flow.reading;
        for (const int neighbour : {k - 1, k + 1}) {
            if (neighbour < 0 || neighbour >= RING_SLOTS || !(face.slots[neighbour].flags & SLOT_BEHIND))
                continue;
            pressure = detail::least(pressure, face.slots[neighbour].pressure.reading);
            flow = detail::least(flow, face.slots[neighbour].flow.reading);
        }
        slot.pressure.edge = static_cast<uint16_t>(pressure - 4 * EDGE);
        slot.flow.edge = static_cast<uint16_t>(flow - 4 * EDGE);
    }
}

namespace detail {

struct BandColours {
    uint16_t line, fill, plan, inside;
};

// One pixel of a band: a filled trace with a bright edge, the target as dashes, a line at half scale, and a line
// where a phase starts. `d16` is the pixel's squared distance from the centre in quarter pixels.
inline uint16_t bandColour(const BandSlot &band, int base, int top, const BandColours &colours, const Slot &slot, int k,
                           int32_t d16, const Palette &palette) {
    if (d16 < square(4 * base))
        return palette.faint; // the zero line
    if (d16 > square(4 * (top + BAND_ABOVE - 2)))
        return palette.hairline; // full scale
    if (k == 0)
        return palette.faint; // the value axis, where the band starts
    const bool behind = slot.flags & SLOT_BEHIND;
    const bool drawn = slot.flags & (SLOT_BEHIND | SLOT_AHEAD);
    const bool onTarget = drawn && band.target > 0 && k % (2 * DASH_SLOTS) < DASH_SLOTS && d16 > square(band.target - 5) &&
                          d16 < square(band.target + 5);
    if (behind) {
        const int missed = static_cast<int>(band.target) - static_cast<int>(band.reading);
        if (onTarget && (missed > 4 * MISSED || missed < -4 * MISSED))
            return colours.plan; // a target the shot missed, under or over
        if (d16 <= square(band.reading))
            return d16 > square(band.edge) ? colours.line : (slot.flags & SLOT_PHASE_START) ? colours.inside : colours.fill;
    } else if (onTarget) {
        return colours.plan;
    }
    if (drawn && (slot.flags & SLOT_PHASE_START))
        return palette.separator;
    const int half = (base + top) / 2;
    return d16 >= square(4 * half) && d16 < square(4 * (half + 1)) ? palette.hairline : palette.background;
}

// One pixel of the ring: slot `k`, squared distance `d16` in quarter pixels, which is at or past the ring's inner
// radius and inside the panel.
inline uint16_t ringColour(const Face &face, int k, int32_t d16, const Palette &palette) {
    const Slot &slot = face.slots[k];
    const bool hand = slot.flags & SLOT_HAND;
    const int rimInner = face.view == View::Dial ? RIM_INNER : GLANCE_RIM_INNER;
    if (d16 >= square(4 * rimInner))
        return d16 >= square(RIM_OUTER_Q) ? palette.background : hand ? palette.text : palette.track[slot.track];
    if (face.view != View::Dial)
        return palette.background;
    if (hand && d16 >= square(4 * FLOW_BASE))
        return palette.text;
    if (d16 >= square(4 * (PRESSURE_BASE - BAND_BELOW))) {
        if (d16 >= square(4 * (PRESSURE_TOP + BAND_ABOVE)))
            return palette.background;
        return bandColour(slot.pressure, PRESSURE_BASE, PRESSURE_TOP,
                          {palette.pressure, palette.pressureFill, palette.pressurePlan, palette.pressureInside}, slot, k, d16,
                          palette);
    }
    if (d16 >= square(4 * (FLOW_TOP + BAND_ABOVE)))
        return palette.background;
    return bandColour(slot.flow, FLOW_BASE, FLOW_TOP, {palette.flow, palette.flowFill, palette.flowPlan, palette.flowInside},
                      slot, k, d16, palette);
}

// The stop control and the page dots, which lie over whatever is under them. False when the pixel is neither.
inline bool controlColour(const Face &face, int x, int y, const Palette &palette, uint16_t &colour) {
    const int x2 = 2 * x + 1, y2 = 2 * y + 1;
    const int32_t stop = square(x2 - STOP_X2) + square(y2 - STOP_Y2); // (2 r)^2 from the stop control's centre
    if (stop <= square(2 * (STOP_RADIUS + 1))) {
        const bool square22 = x2 > STOP_X2 - 2 * STOP_SQUARE && x2 < STOP_X2 + 2 * STOP_SQUARE &&
                              y2 > STOP_Y2 - 2 * STOP_SQUARE && y2 < STOP_Y2 + 2 * STOP_SQUARE;
        colour = stop >= square(2 * (STOP_RADIUS - 1)) ? palette.stopBorder
                 : face.running && square22            ? palette.text
                                                       : palette.stopFill;
        return true;
    }
    for (int dot = 0; dot < 2; dot++) {
        const int centre = CENTRE * 2 + (dot == 0 ? -DOT_STEP2 : DOT_STEP2);
        if (square(x2 - centre) + square(y2 - DOTS_Y2) <= square(2 * DOT_RADIUS)) {
            colour = (dot == 1) == (face.view == View::Glance) ? palette.text : palette.dotOff;
            return true;
        }
    }
    return false;
}

// One pixel of the centre: the weight as a level that rises in a disc and is full at the target weight.
inline uint16_t centreColour(const Face &face, int y, int32_t d16, const Palette &palette) {
    if (!face.cup)
        return palette.background;
    if (y >= face.fillRow)
        return y < face.fillRow + 2 ? palette.cupTop : palette.coffee;
    return d16 >= square(4 * (discOf(face.view) - 2)) ? palette.cupEdge : palette.background;
}

} // namespace detail

// The colour of pixel (x, y): the one rule every painter below applies.
inline uint16_t colourAt(const Face &face, int x, int y, const Palette &palette) {
    const int dx2 = 2 * (x - CENTRE) + 1, dy2 = 2 * (y - CENTRE) + 1;
    const int32_t d4 = dx2 * dx2 + dy2 * dy2; // (2 r)^2
    if (d4 >= detail::square(2 * PANEL_RADIUS))
        return palette.black;
    uint16_t colour;
    if (detail::controlColour(face, x, y, palette, colour))
        return colour;
    if (d4 < detail::square(2 * detail::discOf(face.view)))
        return detail::centreColour(face, y, 4 * d4, palette);
    const int slot = slotOf(dx2, dy2);
    if (slot < 0 || d4 < detail::square(2 * detail::ringInnerOf(face.view)))
        return palette.background;
    return detail::ringColour(face, slot, 4 * d4, palette);
}

namespace detail {

// The smallest box that holds every ring pixel of slots from..to-1, which must lie in one quadrant, with pixels to
// spare on each side.
inline Box boxOfSlots(int from, int to, int innerRadius) {
    int minX = SIZE, minY = SIZE, maxX = -1, maxY = -1;
    // A ring segment's extremes are at its two edges or where it crosses an axis, and axes are slot edges, so the
    // corners of every edge in the range bound it.
    for (int edge = from; edge <= to; edge++) {
        const int full = (edge + RING_FIRST) % FULL_SLOTS;
        const int quadrant = full / QUADRANT_SLOTS; // an edge on an axis is the same point from either side
        const int k = full % QUADRANT_SLOTS;
        for (const int radius : {innerRadius, PANEL_RADIUS}) {
            const int u = static_cast<int>((static_cast<int32_t>(radius) * EDGES.sin[QUADRANT_SLOTS - k]) >> 15);
            const int w = static_cast<int>((static_cast<int32_t>(radius) * EDGES.sin[k]) >> 15);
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
    Box box;
    box.x1 = minX - 2 < 0 ? 0 : minX - 2;
    box.y1 = minY - 2 < 0 ? 0 : minY - 2;
    box.x2 = maxX + 2 > SIZE - 1 ? SIZE - 1 : maxX + 2;
    box.y2 = maxY + 2 > SIZE - 1 ? SIZE - 1 : maxY + 2;
    return box;
}

// Gives every ring pixel of slots from..to-1 (in one quadrant) its colour and returns the box it looked through.
inline Box paintSlots(uint16_t *buffer, const Face &face, const Palette &palette, int from, int to) {
    const int innerRadius = ringInnerOf(face.view);
    const Box box = boxOfSlots(from, to, innerRadius);
    const int32_t inner = square(2 * innerRadius), outer = square(2 * PANEL_RADIUS);
    for (int y = box.y1; y <= box.y2; y++) {
        const int dy2 = 2 * (y - CENTRE) + 1;
        uint16_t *row = buffer + y * SIZE;
        for (int x = box.x1; x <= box.x2; x++) {
            const int dx2 = 2 * (x - CENTRE) + 1;
            const int32_t d4 = dx2 * dx2 + dy2 * dy2;
            if (d4 < inner || d4 >= outer)
                continue;
            const int slot = slotOf(dx2, dy2);
            if (slot >= from && slot < to)
                row[x] = ringColour(face, slot, 4 * d4, palette);
        }
    }
    return box;
}

// The rows y1..y2 of the centre disc, with the stop control where it lies over it.
inline Box paintCentre(uint16_t *buffer, const Face &face, const Palette &palette, int y1, int y2) {
    const int disc = discOf(face.view);
    Box box{CENTRE - disc, y1 < CENTRE - disc ? CENTRE - disc : y1, CENTRE + disc - 1,
            y2 > CENTRE + disc - 1 ? CENTRE + disc - 1 : y2};
    for (int y = box.y1; y <= box.y2; y++) {
        const int dy2 = 2 * (y - CENTRE) + 1;
        uint16_t *row = buffer + y * SIZE;
        for (int x = box.x1; x <= box.x2; x++) {
            const int dx2 = 2 * (x - CENTRE) + 1;
            const int32_t d4 = dx2 * dx2 + dy2 * dy2;
            if (d4 >= square(2 * disc))
                continue;
            if (!controlColour(face, x, y, palette, row[x]))
                row[x] = centreColour(face, y, 4 * d4, palette);
        }
    }
    return box;
}

// The box that holds the stop control and the page dots.
constexpr Box CONTROLS{CENTRE - STOP_RADIUS - 2, 412 - STOP_RADIUS - 2, CENTRE + STOP_RADIUS + 1, 463 + DOT_RADIUS + 1};

// Every pixel of that box by the one rule. It lies in the ring's gap and, on the glance view, partly in the centre.
inline Box paintControls(uint16_t *buffer, const Face &face, const Palette &palette) {
    for (int y = CONTROLS.y1; y <= CONTROLS.y2; y++)
        for (int x = CONTROLS.x1; x <= CONTROLS.x2; x++)
            buffer[y * SIZE + x] = colourAt(face, x, y, palette);
    return CONTROLS;
}

// The ring's four parts, each within one quadrant: the ring starts 40 slots before 9 o'clock.
constexpr int PART_ENDS[] = {80, 200, 320, RING_SLOTS};

template <typename Painted>
void paintSlotRange(uint16_t *buffer, const Face &face, const Palette &palette, int from, int to, Painted &painted) {
    for (const int end : PART_ENDS) {
        if (from >= to)
            return;
        if (from >= end)
            continue;
        const int partEnd = to < end ? to : end;
        painted(paintSlots(buffer, face, palette, from, partEnd));
        from = partEnd;
    }
}

} // namespace detail

// Paints the whole buffer (SIZE * SIZE pixels) for `face`.
inline void paintAll(uint16_t *buffer, const Face &face, const Palette &palette) {
    for (int y = 0; y < SIZE; y++)
        for (int x = 0; x < SIZE; x++)
            buffer[y * SIZE + x] = colourAt(face, x, y, palette);
}

// Brings a buffer that shows `shown` to `face`, painting only what differs, and leaves `shown` equal to `face`.
// `painted` is called with each box that has to reach the screen. A change of view repaints everything.
template <typename Painted>
void repaint(uint16_t *buffer, Face &shown, const Face &face, const Palette &palette, Painted painted) {
    if (shown.view != face.view) {
        paintAll(buffer, face, palette);
        painted(Box{0, 0, SIZE - 1, SIZE - 1});
        shown = face;
        return;
    }
    const int disc = detail::discOf(face.view);
    if (shown.cup != face.cup) {
        painted(detail::paintCentre(buffer, face, palette, CENTRE - disc, CENTRE + disc - 1));
    } else if (face.cup && shown.fillRow != face.fillRow) {
        const int low = shown.fillRow < face.fillRow ? shown.fillRow : face.fillRow;
        const int high = shown.fillRow < face.fillRow ? face.fillRow : shown.fillRow;
        painted(detail::paintCentre(buffer, face, palette, low, high + 1)); // and the two rows of the old level's top
    }
    if (shown.running != face.running)
        painted(detail::paintControls(buffer, face, palette));
    for (int k = 0; k < RING_SLOTS;) {
        if (shown.slots[k] == face.slots[k]) {
            k++;
            continue;
        }
        int end = k + 1;
        while (end < RING_SLOTS && !(shown.slots[end] == face.slots[end]))
            end++;
        detail::paintSlotRange(buffer, face, palette, k, end, painted);
        k = end;
    }
    shown = face;
}

} // namespace radial_shot

#endif // RADIALSHOTPAINT_H
