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
constexpr unsigned long SLOW_PAINT_MS = 20;     // a paint that takes longer is logged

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

bool haveShot = false;           // the model holds a shot
unsigned long shotStarted = 0;   // that shot's BrewProcess::processStarted
unsigned long shotElapsedMs = 0; // for the timer; stops when the shot ends
Reading lastReading;             // for the numbers while the shot runs
bool brewActive = false;         // the stop control is the pause while true
PlanPhase planScratch[MAX_PLAN_PHASES];

#ifdef GM_SHOT_VIEW_DEMO
ScriptedPuck demoPuck; // bench builds: see the header of ScriptedPuck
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

void setText(lv_obj_t *label, const char *text) {
    if (strcmp(lv_label_get_text(label), text) != 0)
        lv_label_set_text(label, text);
}

// Paints what changed into the buffer and tells LVGL which part of the view to copy to the screen again.
void redraw(SlotRange changed) {
    if (changed.empty())
        return;
    const Box box = boxOfSlots(changed);
    const unsigned long before = millis();
    paint(store->pixels, store->shot, palette, box);
    const unsigned long took = millis() - before;
    if (took >= SLOW_PAINT_MS)
        ESP_LOGI(LOG_TAG, "Painted %d by %d pixels in %lu ms", box.width(), box.height(), took);
    if (canvas == nullptr)
        return;
    lv_area_t area;
    area.x1 = static_cast<lv_coord_t>(box.x1);
    area.y1 = static_cast<lv_coord_t>(box.y1);
    area.x2 = static_cast<lv_coord_t>(box.x2);
    area.y2 = static_cast<lv_coord_t>(box.y2);
    lv_obj_invalidate_area(canvas, &area); // the view is at the screen's origin; a hidden view invalidates nothing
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

// A label of fixed width with its text centred on (CENTRE + dx, CENTRE + dy).
lv_obj_t *makeLabel(const lv_font_t *font, lv_coord_t width, lv_coord_t dx, lv_coord_t dy) {
    lv_obj_t *label = lv_label_create(canvas);
    lv_obj_set_style_text_font(label, font, LV_PART_MAIN);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    lv_obj_set_width(label, width);
    lv_label_set_text(label, "");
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

    pressureLabel = makeLabel(&lv_font_montserrat_24, 68, -36, -44);
    pressureCaption = makeLabel(&lv_font_montserrat_14, 68, -36, -23);
    flowLabel = makeLabel(&lv_font_montserrat_24, 68, 36, -44);
    flowCaption = makeLabel(&lv_font_montserrat_14, 68, 36, -23);
    timerLabel = makeLabel(&lv_font_montserrat_34, 140, 0, 8);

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

// Starts the model on a new brew: its plan is the profile's phases.
void startShot(const BrewProcess &brew) {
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
    haveShot = true;
    shotStarted = brew.processStarted;
    shotElapsedMs = 0;
    lastReading = Reading{};
#ifdef GM_SHOT_VIEW_DEMO
    demoPuck.reset();
#endif
    redraw(store->shot.start(planScratch, count));
}

Reading readingOf(const BrewProcess &brew, const Controller &controller, unsigned long elapsedMs) {
    Reading reading;
    reading.pressure = controller.getCurrentPressure();
    reading.flow = controller.getCurrentPumpFlow();
    if (brew.isAdvancedPump()) {
        const bool pressure = brew.getPumpTarget() == PumpTarget::PUMP_TARGET_PRESSURE;
        reading.controlled = pressure ? Controlled::Pressure : Controlled::Flow;
        reading.target = pressure ? brew.getPumpPressure() : brew.getPumpFlow();
    }
#ifdef GM_SHOT_VIEW_DEMO
    reading = demoPuck.step(reading.controlled, reading.target, static_cast<uint32_t>(elapsedMs));
#else
    (void)elapsedMs;
#endif
    return reading;
}

// Brings the model up to date with the brew, as the generated chart's sampling does: on this task, under the process
// lock, from the controller's current values.
void follow(Controller &controller) {
    std::lock_guard<std::recursive_mutex> guard(controller.getProcessLock());
    Process *running = controller.getProcess();
    Process *process = running != nullptr ? running : controller.getLastProcess();
    const BrewProcess *brew =
        process != nullptr && process->getType() == MODE_BREW ? static_cast<BrewProcess *>(process) : nullptr;
    brewActive = brew != nullptr && process == running && process->isActive();
    if (brew != nullptr && (brew->profile.phases.empty() || brew->phaseIndex >= brew->profile.phases.size()))
        return; // mid-change, as DefaultUI::updateBrewProcess guards: keep what is shown
    if (brewActive && (!haveShot || brew->processStarted != shotStarted))
        startShot(*brew);
    if (!haveShot || !store->shot.running())
        return;
    if (brew == nullptr || brew->processStarted != shotStarted) { // stopped and cleared, or replaced unseen
        redraw(store->shot.finish());
        return;
    }
    const unsigned long now = brewActive || brew->finished == 0 ? millis() : brew->finished;
    shotElapsedMs = now - brew->processStarted;
    if (brewActive && brew->phaseIndex != store->shot.phaseIndex())
        redraw(
            store->shot.phaseChanged(brew->phaseIndex, static_cast<uint32_t>(brew->currentPhaseStarted - brew->processStarted)));
    lastReading = readingOf(*brew, controller, shotElapsedMs);
    redraw(store->shot.record(static_cast<uint32_t>(shotElapsedMs), lastReading));
    if (!brewActive)
        redraw(store->shot.finish());
}

void refreshNumbers() {
    char text[8];
    const bool summary = haveShot && !store->shot.running();
    formatTenths(summary ? store->shot.peakPressure() : lastReading.pressure, text);
    setText(pressureLabel, text);
    setText(pressureCaption, summary ? "peak" : "bar");
    formatTenths(summary ? store->shot.averageFlow() : lastReading.flow, text);
    setText(flowLabel, text);
    setText(flowCaption, summary ? "avg" : "ml/s");
    formatClock(static_cast<uint32_t>(shotElapsedMs), text);
    setText(timerLabel, text);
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
    if (chartMode)
        follow(controller); // also while another screen is up, so a shot it comes back to is whole
    if (canvas == nullptr)
        return;
    lv_obj_t *contents = generatedContents();
    const bool show = wanted && contents != nullptr;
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
