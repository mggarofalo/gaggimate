#include "RadialShotView.h"

#include "RadialShotModel.h"

#include <Arduino.h>
#include <cstring>
#include <display/core/Controller.h>
#include <display/core/process/BrewProcess.h>
#include <display/core/process/Process.h>
#include <display/ui/default/eez/actions.h>
#include <display/ui/default/eez/images.h>
#include <display/ui/default/eez/screens.h>
#include <display/ui/default/eez/ui.h>
#include <esp32-hal-psram.h>
#include <lvgl.h>
#include <mutex>
#include <new>

namespace {

using namespace radial_shot;

static_assert(sizeof(lv_color_t) == sizeof(uint16_t), "the view's buffer is one 16-bit pixel per lv_color_t");

constexpr char LOG_TAG[] = "RadialShotView";
constexpr uint32_t LIGHT_THEME_FLOW = 0x0a8f5e; // the theme's progress green cannot be seen on white
constexpr lv_coord_t CONTROL_EXTRA = 16;        // the stop control's touch area reaches this far past its 40x40 image
// A brew first seen later than this is not taken: the samples the view did not see would be drawn with the first
// reading it took. The generated screen shows such a brew. An idle display renders every 2.5 s, so a brew started
// from the web UI can be first seen that late.
constexpr unsigned long LATE_START_MS = 3000;

// The shot and its picture: allocated once in PSRAM the first time the view shows, and kept.
struct Store {
    Shot shot;
    uint16_t pixels[SIZE * SIZE];
};

Store *store = nullptr;
bool storeRefused = false; // the allocation failed: do not ask again, the generated chart stays

// The view's objects. They are children of the generated status screen, which the generated code may delete and create
// again: onDeleted() clears them, and update() builds them again.
lv_obj_t *canvas = nullptr;
lv_obj_t *pressureLabel = nullptr;
lv_obj_t *pressureCaption = nullptr;
lv_obj_t *flowLabel = nullptr;
lv_obj_t *flowCaption = nullptr;
lv_obj_t *timerLabel = nullptr;
lv_obj_t *control = nullptr;

Palette palette;
int paletteTheme = -1; // the theme the buffer was last painted in

bool haveShot = false;           // the model holds the brew the status screen is about, from its start
unsigned long shotStarted = 0;   // that brew's BrewProcess::processStarted
unsigned long shotElapsedMs = 0; // for the timer; stops when the shot ends
Reading lastReading;             // for the numbers while the shot runs
bool brewActive = false;         // the stop control is the pause while true
PlanPhase planScratch[MAX_PLAN_PHASES];

// The numbers' text. The labels show these buffers (lv_label_set_text_static), so a number that changes allocates
// nothing.
constexpr char BAR[] = "bar", PEAK[] = "peak", ML_PER_S[] = "ml/s", AVERAGE[] = "avg";
char pressureText[8] = "";
char flowText[8] = "";
char timerText[8] = "";

#ifdef GM_SHOT_VIEW_DEMO
ScriptedPuck demoPuck; // bench builds: see the header of ScriptedPuck
// Bench builds also time the painting, and log it once when a shot ends. Other builds do not log on these paths.
unsigned long repaints = 0, repaintMs = 0, slowestRepaintMs = 0;
#endif

uint32_t themeRgb(int theme, int slot) { return theme_colors[theme][slot] & 0xffffff; }
uint32_t flowRgb(int theme) { return theme == THEME_ID_LIGHT ? LIGHT_THEME_FLOW : themeRgb(theme, COLOR_ID_PROGRESS); }
uint16_t pixelOf(uint32_t rgb) { return lv_color_hex(rgb).full; }

bool onStatusScreen() { return objects.status_screen != nullptr && lv_scr_act() == objects.status_screen; }

// The generated container that holds the progress and the chart view, or null when the generated screen is not laid
// out as this view expects.
lv_obj_t *generatedContents() {
    if (objects.chart_view == nullptr || objects.status_dials == nullptr || objects.status_screen == nullptr)
        return nullptr;
    lv_obj_t *contents = lv_obj_get_parent(objects.chart_view);
    const bool expected = contents != nullptr && contents != objects.status_screen &&
                          lv_obj_get_parent(contents) == objects.status_screen &&
                          lv_obj_get_parent(objects.status_dials) == objects.status_screen;
    return expected ? contents : nullptr;
}

void setHidden(lv_obj_t *object, bool hidden) {
    if (lv_obj_has_flag(object, LV_OBJ_FLAG_HIDDEN) == hidden)
        return;
    if (hidden)
        lv_obj_add_flag(object, LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_clear_flag(object, LV_OBJ_FLAG_HIDDEN);
}

void setNumber(lv_obj_t *label, char *shown, const char *text) {
    if (strcmp(shown, text) == 0)
        return;
    strcpy(shown, text);
    lv_label_set_text_static(label, shown); // the same buffer: this makes the label measure and draw it again
}

void setCaption(lv_obj_t *label, const char *literal) {
    if (lv_label_get_text(label) != literal)
        lv_label_set_text_static(label, literal);
}

// Paints what changed into the buffer and tells LVGL which parts of the view to copy to the screen again.
void redraw(SlotRange changed) {
    if (changed.empty())
        return;
#ifdef GM_SHOT_VIEW_DEMO
    const unsigned long before = millis();
#endif
    paint(store->pixels, store->shot, palette, changed, [](const Box &box) {
        if (canvas == nullptr)
            return;
        lv_area_t area;
        area.x1 = static_cast<lv_coord_t>(box.x1);
        area.y1 = static_cast<lv_coord_t>(box.y1);
        area.x2 = static_cast<lv_coord_t>(box.x2);
        area.y2 = static_cast<lv_coord_t>(box.y2);
        lv_obj_invalidate_area(canvas, &area); // the view is at the screen's origin; a hidden view invalidates nothing
    });
#ifdef GM_SHOT_VIEW_DEMO
    const unsigned long took = millis() - before;
    repaints++;
    repaintMs += took;
    slowestRepaintMs = took > slowestRepaintMs ? took : slowestRepaintMs;
#endif
}

// The view's labels and control in the current theme's colours.
void styleObjects() {
    const int theme = paletteTheme;
    const uint32_t background = themeRgb(theme, COLOR_ID_DARK);
    const uint32_t text = themeRgb(theme, COLOR_ID_NICE_WHITE);
    const lv_color_t mid = lv_color_hex(mixRgb(text, background, MID_MIX_PCT));
    lv_obj_set_style_text_color(pressureLabel, lv_color_hex(themeRgb(theme, COLOR_ID_PRESSURE)), LV_PART_MAIN);
    lv_obj_set_style_text_color(flowLabel, lv_color_hex(flowRgb(theme)), LV_PART_MAIN);
    lv_obj_set_style_text_color(pressureCaption, mid, LV_PART_MAIN);
    lv_obj_set_style_text_color(flowCaption, mid, LV_PART_MAIN);
    lv_obj_set_style_text_color(timerLabel, lv_color_hex(text), LV_PART_MAIN);
    lv_obj_set_style_img_recolor(control, lv_color_hex(text), LV_PART_MAIN);
}

// Repaints the whole buffer when the theme is not the one it was painted in.
void followTheme() {
    const int theme = static_cast<int>(eez_flow_get_selected_theme_index());
    if (theme == paletteTheme)
        return;
    paletteTheme = theme;
    const uint32_t background = themeRgb(theme, COLOR_ID_DARK);
    const uint32_t text = themeRgb(theme, COLOR_ID_NICE_WHITE);
    const uint32_t pressure = themeRgb(theme, COLOR_ID_PRESSURE);
    const uint32_t flow = flowRgb(theme);
    palette.background = pixelOf(background);
    palette.text = pixelOf(text);
    palette.mid = pixelOf(mixRgb(text, background, MID_MIX_PCT));
    palette.faint = pixelOf(mixRgb(text, background, FAINT_MIX_PCT));
    palette.pressure = pixelOf(pressure);
    palette.pressureGhost = pixelOf(mixRgb(pressure, background, GHOST_MIX_PCT));
    palette.flow = pixelOf(flow);
    palette.flowGhost = pixelOf(mixRgb(flow, background, GHOST_MIX_PCT));
    fill(store->pixels, palette.background);
    redraw({0, SLOTS});
    if (canvas == nullptr)
        return;
    lv_obj_invalidate(canvas); // the centre and the corners too
    styleObjects();
}

void onDeleted(lv_event_t *) { // the generated code deleted the status screen, and the view's objects with it
    canvas = pressureLabel = pressureCaption = flowLabel = flowCaption = timerLabel = control = nullptr;
}

// A label of fixed width that shows `text`, which must outlive it, centred on (CENTRE + dx, CENTRE + dy).
lv_obj_t *makeLabel(const lv_font_t *font, const char *text, lv_coord_t width, lv_coord_t dx, lv_coord_t dy) {
    lv_obj_t *label = lv_label_create(canvas);
    lv_obj_set_style_text_font(label, font, LV_PART_MAIN);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    lv_obj_set_width(label, width);
    lv_label_set_text_static(label, text);
    lv_obj_align(label, LV_ALIGN_CENTER, dx, dy);
    return label;
}

// Builds the view over the status screen. Leaves `canvas` null when it cannot: then nothing is hidden and the
// generated chart shows.
void build() {
    if (storeRefused || generatedContents() == nullptr)
        return;
    if (lv_disp_get_hor_res(nullptr) != SIZE || lv_disp_get_ver_res(nullptr) != SIZE)
        return; // the dial is laid out for this panel only
    if (store == nullptr) {
        void *memory = ps_malloc(sizeof(Store));
        if (memory == nullptr) {
            storeRefused = true;
            ESP_LOGE(LOG_TAG, "No memory for the view (%u bytes): the chart stays", static_cast<unsigned>(sizeof(Store)));
            return;
        }
        store = new (memory) Store;
        paletteTheme = -1; // nothing is painted yet: followTheme() paints the empty dial
        ESP_LOGI(LOG_TAG, "Allocated %u bytes; PSRAM free now %u", static_cast<unsigned>(sizeof(Store)),
                 static_cast<unsigned>(ESP.getFreePsram()));
    }

    canvas = lv_canvas_create(objects.status_screen);
    lv_canvas_set_buffer(canvas, store->pixels, SIZE, SIZE, LV_IMG_CF_TRUE_COLOR);
    lv_obj_set_pos(canvas, 0, 0);
    lv_obj_clear_flag(canvas, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(canvas, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(canvas, onDeleted, LV_EVENT_DELETE, nullptr);

    pressureLabel = makeLabel(&lv_font_montserrat_24, pressureText, 68, -36, -44);
    pressureCaption = makeLabel(&lv_font_montserrat_14, BAR, 68, -36, -23);
    flowLabel = makeLabel(&lv_font_montserrat_24, flowText, 68, 36, -44);
    flowCaption = makeLabel(&lv_font_montserrat_14, ML_PER_S, 68, 36, -23);
    timerLabel = makeLabel(&lv_font_montserrat_34, timerText, 140, 0, 8);

    control = lv_img_create(canvas);
    lv_img_set_src(control, &img_pause_40x40);
    lv_obj_set_style_img_recolor_opa(control, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_align(control, LV_ALIGN_CENTER, 0, 52);
    lv_obj_add_flag(control, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_ext_click_area(control, CONTROL_EXTRA);
    lv_obj_add_event_cb(control, action_on_brew_cancel, LV_EVENT_CLICKED, nullptr); // what the generated buttons call

    if (paletteTheme >= 0)
        styleObjects(); // a view built again over a buffer that is already painted
}

// What one pass reads of the brew. It is copied out under the process lock, which the controller's logic and the
// scale's callback wait for, so that nothing is painted while the lock is held.
struct Seen {
    bool brew = false;    // there is a brew, running or the last one
    bool settled = true;  // false while the brew's profile and its phase index do not agree: keep what is shown
    bool active = false;  // the brew is running
    bool fresh = false;   // a brew the model does not hold, seen early enough: planScratch holds its plan
    size_t planCount = 0; // the phases in planScratch
    unsigned long started = 0;
    unsigned long finished = 0;
    unsigned long phaseStarted = 0;
    size_t phaseIndex = 0;
    Controlled controlled = Controlled::None; // what the pump is told to follow now
    float target = 0.0f;
};

// The profile's phases as the model's plan, in planScratch.
size_t copyPlan(const BrewProcess &brew) {
    size_t count = 0;
    for (const Phase &phase : brew.profile.phases) {
        if (count == MAX_PLAN_PHASES)
            break;
        PlanPhase &planned = planScratch[count++];
        planned = PlanPhase{};
        planned.durationMs = phase.duration > 0.0f ? static_cast<uint32_t>(phase.duration * 1000.0f) : 0;
        if (phase.pumpIsSimple)
            continue;
        const bool pressure = phase.pumpAdvanced.target == PumpTarget::PUMP_TARGET_PRESSURE;
        planned.controlled = pressure ? Controlled::Pressure : Controlled::Flow;
        planned.target = pressure ? phase.pumpAdvanced.pressure : phase.pumpAdvanced.flow; // -1: known only at its start
    }
    return count;
}

Seen see(Controller &controller) {
    Seen seen;
    std::lock_guard<std::recursive_mutex> guard(controller.getProcessLock());
    Process *running = controller.getProcess();
    Process *process = running != nullptr ? running : controller.getLastProcess();
    if (process == nullptr || process->getType() != MODE_BREW)
        return seen;
    const BrewProcess &brew = *static_cast<BrewProcess *>(process);
    seen.brew = true;
    seen.active = process == running && process->isActive();
    seen.settled = !brew.profile.phases.empty() && brew.phaseIndex < brew.profile.phases.size();
    if (!seen.settled)
        return seen; // mid-change, as DefaultUI::updateBrewProcess guards
    seen.started = brew.processStarted;
    seen.finished = brew.finished;
    seen.phaseStarted = brew.currentPhaseStarted;
    seen.phaseIndex = brew.phaseIndex;
    if (brew.isAdvancedPump()) {
        const bool pressure = brew.getPumpTarget() == PumpTarget::PUMP_TARGET_PRESSURE;
        seen.controlled = pressure ? Controlled::Pressure : Controlled::Flow;
        seen.target = pressure ? brew.getPumpPressure() : brew.getPumpFlow();
    }
    const bool held = haveShot && seen.started == shotStarted;
    seen.fresh = !held && seen.active && millis() - seen.started <= LATE_START_MS;
    if (seen.fresh)
        seen.planCount = copyPlan(brew);
    return seen;
}

// Ends the model's shot, if it is running.
void endShot() {
    if (!store->shot.running())
        return;
    redraw(store->shot.finish());
#ifdef GM_SHOT_VIEW_DEMO
    ESP_LOGI(LOG_TAG, "Shot ended: %lu repaints took %lu ms, the slowest %lu ms", repaints, repaintMs, slowestRepaintMs);
#endif
}

// Brings the model up to date with the brew, as the generated chart's sampling does: on this task, from the
// controller's current values.
void follow(Controller &controller) {
    const Seen seen = see(controller);
    brewActive = seen.active;
    if (!seen.settled)
        return;
    if (seen.fresh) {
        haveShot = true;
        shotStarted = seen.started;
        shotElapsedMs = 0;
        lastReading = Reading{};
#ifdef GM_SHOT_VIEW_DEMO
        demoPuck.reset();
        repaints = repaintMs = slowestRepaintMs = 0;
#endif
        redraw(store->shot.start(planScratch, seen.planCount));
    }
    const bool held = haveShot && seen.brew && seen.started == shotStarted;
    if (!held) {
        endShot(); // stopped and cleared, or replaced
        if (seen.brew)
            haveShot = false; // a brew the view did not see start: the generated screen shows it
        return;
    }
    if (!store->shot.running())
        return;
    const unsigned long now = seen.active || seen.finished == 0 ? millis() : seen.finished;
    shotElapsedMs = now - seen.started;
    if (seen.active && seen.phaseIndex != store->shot.phaseIndex())
        redraw(store->shot.phaseChanged(seen.phaseIndex, static_cast<uint32_t>(seen.phaseStarted - seen.started)));
    lastReading.pressure = controller.getCurrentPressure();
    lastReading.flow = controller.getCurrentPumpFlow();
    lastReading.controlled = seen.controlled;
    lastReading.target = seen.target;
#ifdef GM_SHOT_VIEW_DEMO
    lastReading = demoPuck.step(seen.controlled, seen.target, static_cast<uint32_t>(shotElapsedMs));
#endif
    redraw(store->shot.record(static_cast<uint32_t>(shotElapsedMs), lastReading));
    if (!seen.active)
        endShot();
}

void refreshNumbers() {
    char text[8];
    const bool summary = !store->shot.running();
    formatTenths(summary ? store->shot.peakPressure() : lastReading.pressure, text);
    setNumber(pressureLabel, pressureText, text);
    setCaption(pressureCaption, summary ? PEAK : BAR);
    formatTenths(summary ? store->shot.averageFlow() : lastReading.flow, text);
    setNumber(flowLabel, flowText, text);
    setCaption(flowCaption, summary ? AVERAGE : ML_PER_S);
    formatClock(static_cast<uint32_t>(shotElapsedMs), text);
    setNumber(timerLabel, timerText, text);
    const void *image = brewActive ? &img_pause_40x40 : &img_check_40x40;
    if (lv_img_get_src(control) != image)
        lv_img_set_src(control, image);
}

} // namespace

void radial_shot_view::update(Controller &controller, bool chartMode) {
    const bool wanted = chartMode && onStatusScreen();
    if (wanted && canvas == nullptr)
        build();
    if (store == nullptr)
        return; // the view has never shown: nothing of it exists and nothing is hidden
    followTheme();
    follow(controller); // whatever the mode and the screen, so a shot the view comes back to is whole
    if (canvas == nullptr)
        return;
    lv_obj_t *contents = generatedContents();
    const bool show = wanted && contents != nullptr && haveShot;
    setHidden(canvas, !show);
    if (contents != nullptr) {
        setHidden(objects.status_dials, show);
        setHidden(contents, show);
    }
    if (show)
        refreshNumbers();
}

radial_shot_view::State radial_shot_view::state() {
    State result;
    result.built = store != nullptr && canvas != nullptr;
    if (!result.built)
        return result;
    result.shown = onStatusScreen() && !lv_obj_has_flag(canvas, LV_OBJ_FLAG_HIDDEN);
    lv_obj_t *contents = generatedContents();
    result.dialsHidden = objects.status_dials != nullptr && lv_obj_has_flag(objects.status_dials, LV_OBJ_FLAG_HIDDEN);
    result.contentsHidden = contents != nullptr && lv_obj_has_flag(contents, LV_OBJ_FLAG_HIDDEN);
    result.running = store->shot.running();
    result.stopIsPause = lv_img_get_src(control) == &img_pause_40x40;
    result.samples = store->shot.samples();
    result.periodMs = store->shot.periodMs();
    lv_area_t area;
    lv_obj_get_coords(control, &area);
    result.controlX = (area.x1 + area.x2) / 2;
    result.controlY = (area.y1 + area.y2) / 2;
    return result;
}
