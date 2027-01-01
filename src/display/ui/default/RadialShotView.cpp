#include "RadialShotView.h"

#include "RadialShotPaint.h"

#include <Arduino.h>
#include <cstring>
#include <display/core/Controller.h>
#include <display/core/Settings.h>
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

// The digits and the point of Montserrat Medium at 64 and 96 px: radial_shot_digits_64.c and _96.c.
LV_FONT_DECLARE(radial_shot_digits_64)
LV_FONT_DECLARE(radial_shot_digits_96)

namespace {

using namespace radial_shot;

static_assert(sizeof(lv_color_t) == sizeof(uint16_t), "the view's buffer is one 16-bit pixel per lv_color_t");

constexpr char LOG_TAG[] = "RadialShotView";
// A brew first seen later than this is not taken: the samples the view did not see would be drawn with the first
// reading it took. The generated screen shows such a brew. An idle display renders every 2.5 s, so a brew started
// from the web UI can be first seen that late.
constexpr unsigned long LATE_START_MS = 3000;
constexpr lv_coord_t CONTROL_SIZE = 76; // the stop control's touch area: its 60 px disc and 8 px around it
constexpr lv_coord_t CONTROL_Y = 412;   // the disc's centre, as the painter has it
constexpr int SCALE_LABEL_PCT = 80;     // how much of its band's colour a scale label has

// The colours the theme does not have. Light needs its own: the dark ones cannot be seen on white.
struct Scheme {
    uint32_t coffee, crema, weight, warn, tempLow, tempInRange;
};
constexpr Scheme DARK_SCHEME{0x4A2E16, 0xE6B476, 0xE6B476, 0xFF6248, 0xFFD040, 0x7ED656};
constexpr Scheme LIGHT_SCHEME{0xE3CDAF, 0xA8763A, 0x8A5A1E, 0xD43A1E, 0x9A6B00, 0x2E8B2E};
constexpr uint32_t LIGHT_THEME_FLOW = 0x0A8F5E; // the theme's progress green cannot be seen on white

// Where the words and numbers go in a view, as the centre of each line, and in which font. A unit sits after its
// number, `unitGap` to the right and `unitDrop` lower, and the pair is centred.
struct Layout {
    lv_coord_t noteY;
    const lv_font_t *noteFont;
    lv_coord_t heroY;
    const lv_font_t *heroFont, *heroUnitFont;
    lv_coord_t heroUnitGap, heroUnitDrop;
    lv_coord_t subY;
    const lv_font_t *subFont, *subStrongFont;
    lv_coord_t rowY;
    const lv_font_t *rowFont;
    lv_coord_t captionY;
    const lv_font_t *captionFont;
    lv_coord_t spanOfThree, spanOfTwo; // between the columns' centres
    lv_coord_t temperatureY;
    const lv_font_t *temperatureFont, *temperatureUnitFont;
    lv_coord_t temperatureUnitGap, temperatureUnitDrop;
};
const Layout DIAL{158,
                  &lv_font_montserrat_14,
                  203,
                  &radial_shot_digits_64,
                  &lv_font_montserrat_24,
                  8,
                  12,
                  240,
                  &lv_font_montserrat_14,
                  &lv_font_montserrat_16,
                  270,
                  &lv_font_montserrat_24,
                  290,
                  &lv_font_montserrat_14,
                  66,
                  100,
                  320,
                  &lv_font_montserrat_24,
                  &lv_font_montserrat_14,
                  3,
                  3};
// With a scale the weight is the large number and three smaller ones share the row.
const Layout GLANCE_WEIGHT{84,
                           &lv_font_montserrat_16,
                           142,
                           &radial_shot_digits_96,
                           &lv_font_montserrat_34,
                           12,
                           19,
                           198,
                           &lv_font_montserrat_16,
                           &lv_font_montserrat_18,
                           246,
                           &lv_font_montserrat_34,
                           274,
                           &lv_font_montserrat_16,
                           100,
                           150,
                           326,
                           &lv_font_montserrat_34,
                           &lv_font_montserrat_16,
                           4,
                           5};
const Layout GLANCE{84,
                    &lv_font_montserrat_16,
                    142,
                    &radial_shot_digits_96,
                    &lv_font_montserrat_34,
                    12,
                    19,
                    198,
                    &lv_font_montserrat_16,
                    &lv_font_montserrat_18,
                    254,
                    &radial_shot_digits_64,
                    296,
                    &lv_font_montserrat_16,
                    100,
                    164,
                    340,
                    &lv_font_montserrat_34,
                    &lv_font_montserrat_16,
                    4,
                    5};
// The value scale's top, written where each band starts: 8.5 degrees before the ring does, 8 px under full scale.
constexpr lv_coord_t PRESSURE_SCALE_X = 163, PRESSURE_SCALE_Y = 435, FLOW_SCALE_X = 184, FLOW_SCALE_Y = 383;
constexpr lv_coord_t SCALE_UNIT_DROP = 14;
constexpr char BAR[] = "bar", ML_PER_S[] = "ml/s";

// The shot, its picture and what the pass works with: allocated once in PSRAM the first time a view shows, and kept.
struct Store {
    Shot shot;
    Face shown;      // what `pixels` shows
    Face next;       // what it should show: the pass's scratch
    Readout readout; // the words and numbers of the pass
    Plan plan;       // the profile of a brew that has just started
    uint16_t pixels[SIZE * SIZE];
};

Store *store = nullptr;
bool storeRefused = false; // the allocation failed: do not ask again, the generated chart stays

// One label and what it shows. The label shows `text` itself (lv_label_set_text_static), so a number that changes
// allocates nothing.
struct Text {
    lv_obj_t *label = nullptr;
    char text[sizeof(Readout::sub)] = "";
    const lv_font_t *font = nullptr;
    uint32_t rgb = 0xFF000000; // no colour yet
    lv_coord_t x = -1, y = -1;
};
enum TextId {
    NOTE,
    HERO,
    HERO_UNIT,
    SUB,
    VALUE, // three columns
    CAPTION = VALUE + 3,
    TEMPERATURE = CAPTION + 3,
    TEMPERATURE_UNIT,
    PRESSURE_SCALE,
    PRESSURE_SCALE_UNIT,
    FLOW_SCALE,
    FLOW_SCALE_UNIT,
    TEXT_COUNT
};
Text texts[TEXT_COUNT];

// The view's objects. They are children of the generated status screen, which the generated code may delete and create
// again: onDeleted() clears them, and update() builds them again.
lv_obj_t *canvas = nullptr;
lv_obj_t *control = nullptr; // the stop control's touch area; the painter draws it
lv_obj_t *check = nullptr;   // the check of a finished shot, over the control

Palette palette;
int paletteTheme = -1;     // the theme `palette` is mixed for
bool pictureValid = false; // `store->pixels` shows `store->shown` in `palette`

bool haveShot = false;         // the model holds the brew the status screen is about, from its start
unsigned long shotStarted = 0; // that brew's BrewProcess::processStarted
bool swiped = false;           // the person chose a view for this brew
View swipedView = View::Dial;  // that view
View shownView = View::Dial;   // the view of the last pass that showed one
bool viewShown = false;        // the view is on the display

#ifdef GM_SHOT_VIEW_DEMO
ScriptedPuck demoPuck; // bench builds: see the header of ScriptedPuck
// Bench builds also time the painting, and log it once when a shot ends. Other builds do not log on these paths.
unsigned long repaints = 0, repaintMs = 0, slowestRepaintMs = 0;
#endif

uint32_t themeRgb(int slot) { return theme_colors[paletteTheme][slot] & 0xffffff; }
uint32_t backgroundRgb() { return themeRgb(COLOR_ID_DARK); }
uint32_t textRgb() { return themeRgb(COLOR_ID_NICE_WHITE); }
uint32_t pressureRgb() { return themeRgb(COLOR_ID_PRESSURE); }
uint32_t flowRgb() { return paletteTheme == THEME_ID_LIGHT ? LIGHT_THEME_FLOW : themeRgb(COLOR_ID_PROGRESS); }
const Scheme &scheme() { return paletteTheme == THEME_ID_LIGHT ? LIGHT_SCHEME : DARK_SCHEME; }

uint32_t toneRgb(Tone tone) {
    switch (tone) {
    case Tone::Soft:
        return mixRgb(textRgb(), backgroundRgb(), SOFT_PCT);
    case Tone::Pressure:
        return pressureRgb();
    case Tone::Flow:
        return flowRgb();
    case Tone::Weight:
        return scheme().weight;
    case Tone::Warn:
    case Tone::TempHigh:
        return scheme().warn;
    case Tone::TempLow:
        return scheme().tempLow;
    case Tone::TempInRange:
        return scheme().tempInRange;
    case Tone::Text:
        break;
    }
    return textRgb();
}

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

lv_coord_t widthOf(const char *text, const lv_font_t *font) {
    return lv_txt_get_width(text, static_cast<uint32_t>(strlen(text)), font, 0, LV_TEXT_FLAG_NONE);
}

// Makes a label show `text` in `font` and colour `rgb`, with its left edge at `x` and its line centred on `y`. Only
// what differs from what it shows is written.
void show(TextId id, const char *text, const lv_font_t *font, uint32_t rgb, lv_coord_t x, lv_coord_t y) {
    Text &shown = texts[id];
    if (shown.font != font) {
        shown.font = font;
        lv_obj_set_style_text_font(shown.label, font, LV_PART_MAIN);
    }
    if (shown.rgb != rgb) {
        shown.rgb = rgb;
        lv_obj_set_style_text_color(shown.label, lv_color_hex(rgb), LV_PART_MAIN);
    }
    if (strcmp(shown.text, text) != 0) {
        strncpy(shown.text, text, sizeof(shown.text) - 1);
        lv_label_set_text_static(shown.label, shown.text); // the same buffer: this makes the label measure it again
    }
    const lv_coord_t top = y - font->line_height / 2;
    if (shown.x != x || shown.y != top) {
        shown.x = x;
        shown.y = top;
        lv_obj_set_pos(shown.label, x, top);
    }
}

void showCentred(TextId id, const char *text, const lv_font_t *font, uint32_t rgb, lv_coord_t x, lv_coord_t y) {
    show(id, text, font, rgb, x - widthOf(text, font) / 2, y);
}

// A number with a smaller unit after it, the pair centred on `x`.
void showWithUnit(TextId id, TextId unitId, const char *text, const char *unit, const lv_font_t *font, const lv_font_t *unitFont,
                  uint32_t rgb, lv_coord_t x, lv_coord_t y, lv_coord_t gap, lv_coord_t drop) {
    const lv_coord_t width = widthOf(text, font);
    const lv_coord_t unitWidth = unit[0] != '\0' ? widthOf(unit, unitFont) + gap : 0;
    const lv_coord_t left = x - (width + unitWidth) / 2;
    show(id, text, font, rgb, left, y);
    show(unitId, unit, unitFont, toneRgb(Tone::Soft), left + width + gap, y + drop);
}

// The words and numbers of `view`, in its layout.
void refreshTexts(View view) {
    Readout &r = store->readout;
    store->shot.read(view, r);
    const Layout &at = view == View::Dial ? DIAL : store->shot.hasWeight() ? GLANCE_WEIGHT : GLANCE;
    showCentred(NOTE, r.note, at.noteFont, toneRgb(r.noteTone), CENTRE, at.noteY);
    showWithUnit(HERO, HERO_UNIT, r.hero, r.heroUnit, at.heroFont, at.heroUnitFont, toneRgb(r.heroTone), CENTRE, at.heroY,
                 at.heroUnitGap, at.heroUnitDrop);
    showCentred(SUB, r.sub, r.subStrong ? at.subStrongFont : at.subFont, toneRgb(r.subStrong ? Tone::Text : Tone::Soft), CENTRE,
                at.subY);
    const lv_coord_t span = r.columns == 3 ? at.spanOfThree : at.spanOfTwo;
    for (int i = 0; i < 3; i++) {
        const bool used = i < r.columns;
        // Twice the column's place from the middle, so two columns sit half a span to each side.
        const lv_coord_t x = CENTRE + (used ? (2 * i - (r.columns - 1)) * span / 2 : 0);
        showCentred(static_cast<TextId>(VALUE + i), used ? r.column[i].value : "", at.rowFont,
                    toneRgb(used ? r.column[i].tone : Tone::Text), x, at.rowY);
        showCentred(static_cast<TextId>(CAPTION + i), used ? r.column[i].caption : "", at.captionFont, toneRgb(Tone::Soft), x,
                    at.captionY);
    }
    showWithUnit(TEMPERATURE, TEMPERATURE_UNIT, r.temperature, r.temperature[0] != '\0' ? r.temperatureUnit : "",
                 at.temperatureFont, at.temperatureUnitFont, toneRgb(r.temperatureTone), CENTRE, at.temperatureY,
                 at.temperatureUnitGap, at.temperatureUnitDrop);
    // The dial writes the value scale's top where each band starts. They turn bright for a moment when it grows.
    const bool dial = view == View::Dial;
    const lv_font_t *small = &lv_font_montserrat_14;
    const uint32_t pressure = r.scaleSaid ? textRgb() : mixRgb(pressureRgb(), backgroundRgb(), SCALE_LABEL_PCT);
    const uint32_t flow = r.scaleSaid ? textRgb() : mixRgb(flowRgb(), backgroundRgb(), SCALE_LABEL_PCT);
    showCentred(PRESSURE_SCALE, dial ? r.scaleTop : "", small, pressure, PRESSURE_SCALE_X, PRESSURE_SCALE_Y);
    showCentred(PRESSURE_SCALE_UNIT, dial ? BAR : "", small, pressure, PRESSURE_SCALE_X, PRESSURE_SCALE_Y + SCALE_UNIT_DROP);
    showCentred(FLOW_SCALE, dial ? r.scaleTop : "", small, flow, FLOW_SCALE_X, FLOW_SCALE_Y);
    showCentred(FLOW_SCALE_UNIT, dial ? ML_PER_S : "", small, flow, FLOW_SCALE_X, FLOW_SCALE_Y + SCALE_UNIT_DROP);
}

// The colours of the selected theme, when they are not the ones the picture is in.
void followTheme() {
    const int theme = static_cast<int>(eez_flow_get_selected_theme_index());
    if (theme == paletteTheme)
        return;
    paletteTheme = theme;
    const Theme colours{backgroundRgb(), textRgb(), pressureRgb(), flowRgb(), scheme().coffee, scheme().crema};
    palette = makePalette(colours, [](uint32_t rgb) { return lv_color_hex(rgb).full; });
    pictureValid = false;
    if (check != nullptr)
        lv_obj_set_style_img_recolor(check, lv_color_hex(textRgb()), LV_PART_MAIN);
}

// Brings the picture to what `view` shows of the shot now, painting only what changed, and tells LVGL which parts of
// it to copy to the screen again.
void paintPicture(View view) {
#ifdef GM_SHOT_VIEW_DEMO
    const unsigned long before = millis();
#endif
    describe(store->shot, view, store->next);
    if (!pictureValid) {
        paintAll(store->pixels, store->next, palette);
        store->shown = store->next;
        pictureValid = true;
        lv_obj_invalidate(canvas);
    } else {
        repaint(store->pixels, store->shown, store->next, palette, [](const Box &box) {
            lv_area_t area;
            area.x1 = static_cast<lv_coord_t>(box.x1);
            area.y1 = static_cast<lv_coord_t>(box.y1);
            area.x2 = static_cast<lv_coord_t>(box.x2);
            area.y2 = static_cast<lv_coord_t>(box.y2);
            lv_obj_invalidate_area(canvas, &area); // the view is at the screen's origin
        });
    }
#ifdef GM_SHOT_VIEW_DEMO
    const unsigned long took = millis() - before;
    repaints++;
    repaintMs += took;
    slowestRepaintMs = took > slowestRepaintMs ? took : slowestRepaintMs;
#endif
}

void onDeleted(lv_event_t *) { // the generated code deleted the status screen, and the view's objects with it
    canvas = control = check = nullptr;
    for (Text &text : texts)
        text = Text{};
    viewShown = false;
}

// A swipe left or right on the status screen shows the other view, for this brew. The generated handler on the same
// screen takes the swipe up. Waiting for release here, as that one does, keeps a swipe that started on the stop
// control from also being a click on it.
void onGesture(lv_event_t *) {
    if (!viewShown)
        return;
    lv_indev_t *indev = lv_indev_get_act();
    const lv_dir_t direction = lv_indev_get_gesture_dir(indev);
    if (direction != LV_DIR_LEFT && direction != LV_DIR_RIGHT)
        return;
    lv_indev_wait_release(indev);
    swiped = true;
    swipedView = shownView == View::Dial ? View::Glance : View::Dial;
}

// Builds the view over the status screen. Leaves `canvas` null when it cannot: then nothing is hidden and the
// generated chart shows.
void build() {
    if (storeRefused || generatedContents() == nullptr)
        return;
    if (lv_disp_get_hor_res(nullptr) != SIZE || lv_disp_get_ver_res(nullptr) != SIZE)
        return; // the views are laid out for this panel only
    if (store == nullptr) {
        void *memory = ps_malloc(sizeof(Store));
        if (memory == nullptr) {
            storeRefused = true;
            ESP_LOGE(LOG_TAG, "No memory for the view (%u bytes): the chart stays", static_cast<unsigned>(sizeof(Store)));
            return;
        }
        store = new (memory) Store;
        ESP_LOGI(LOG_TAG, "Allocated %u bytes; PSRAM free now %u", static_cast<unsigned>(sizeof(Store)),
                 static_cast<unsigned>(ESP.getFreePsram()));
    }
    pictureValid = false; // nothing is painted yet, or the picture was for a screen that is gone

    canvas = lv_canvas_create(objects.status_screen);
    lv_canvas_set_buffer(canvas, store->pixels, SIZE, SIZE, LV_IMG_CF_TRUE_COLOR);
    lv_obj_set_pos(canvas, 0, 0);
    lv_obj_clear_flag(canvas, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(canvas, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(canvas, onDeleted, LV_EVENT_DELETE, nullptr);
    lv_obj_add_event_cb(objects.status_screen, onGesture, LV_EVENT_GESTURE, nullptr); // goes when the screen is deleted

    for (Text &text : texts) {
        text = Text{};
        text.label = lv_label_create(canvas);
        lv_label_set_text_static(text.label, text.text);
    }

    control = lv_obj_create(canvas);
    lv_obj_remove_style_all(control); // nothing of it is drawn
    lv_obj_set_size(control, CONTROL_SIZE, CONTROL_SIZE);
    lv_obj_set_pos(control, CENTRE - CONTROL_SIZE / 2, CONTROL_Y - CONTROL_SIZE / 2);
    lv_obj_clear_flag(control, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(control, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(control, action_on_brew_cancel, LV_EVENT_CLICKED, nullptr); // what the generated buttons call

    check = lv_img_create(canvas);
    lv_img_set_src(check, &img_check_40x40);
    lv_obj_set_style_img_recolor_opa(check, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_pos(check, CENTRE - 20, CONTROL_Y - 20);
    lv_obj_add_flag(check, LV_OBJ_FLAG_HIDDEN);
    if (paletteTheme >= 0)
        lv_obj_set_style_img_recolor(check, lv_color_hex(textRgb()), LV_PART_MAIN);
}

// What one pass reads of the brew. It is copied out under the process lock, which the controller's logic and the
// scale's callback wait for, so that nothing is painted while the lock is held.
struct Seen {
    bool brew = false;   // there is a brew, running or the last one
    bool settled = true; // false while the brew's profile and its phase index do not agree: keep what is shown
    bool active = false; // the brew is running
    bool fresh = false;  // a brew the model does not hold, seen early enough: store->plan holds its plan
    unsigned long started = 0;
    unsigned long finished = 0;
    unsigned long phaseStarted = 0;
    size_t phaseIndex = 0;
    Controlled controlled = Controlled::None; // what the pump is told to follow now
    float target = 0.0f;                      // as the controller applies it, eased over a transition
    float weight = 0.0f;                      // the brew's latest weight, whatever it came from
    Exit exit = Exit::Finished;               // why it ended, when it has
};

// The profile's phases and its weight target as the model's plan, in store->plan.
void copyPlan(const BrewProcess &brew) {
    Plan &plan = store->plan;
    plan = Plan{};
    for (const Phase &phase : brew.profile.phases) {
        if (plan.count == MAX_PLAN_PHASES)
            break;
        PlanPhase &planned = plan.phases[plan.count++];
        planned.durationMs = phase.duration > 0.0f ? static_cast<uint32_t>(phase.duration * 1000.0f) : 0;
        if (phase.pumpIsSimple)
            continue;
        const bool pressure = phase.pumpAdvanced.target == PumpTarget::PUMP_TARGET_PRESSURE;
        planned.controlled = pressure ? Controlled::Pressure : Controlled::Flow;
        planned.target = pressure ? phase.pumpAdvanced.pressure : phase.pumpAdvanced.flow; // -1: known only at its start
    }
    plan.targetWeight = brew.target == ProcessTarget::VOLUMETRIC ? static_cast<float>(brew.getBrewVolume()) : 0.0f;
    plan.dose = brew.profile.dose;
}

// Why the brew ended: the firmware's reason for its last phase, or stopped by hand when it did not finish, which is
// how ShotHistoryPlugin records it.
Exit exitOf(const BrewProcess &brew) {
    if (brew.processPhase != ProcessPhase::FINISHED)
        return Exit::Stopped;
    switch (brew.lastExitReason) {
    case PhaseExitReason::TARGET_VOLUMETRIC:
    case PhaseExitReason::TARGET_RATIO:
        return Exit::TargetReached;
    case PhaseExitReason::ABORTED:
        return Exit::Stopped;
    case PhaseExitReason::SAFETY:
        return Exit::Safety;
    default:
        return Exit::Finished;
    }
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
    seen.weight = static_cast<float>(brew.currentVolume);
    seen.exit = exitOf(brew);
    if (brew.isAdvancedPump()) {
        const bool pressure = brew.getPumpTarget() == PumpTarget::PUMP_TARGET_PRESSURE;
        seen.controlled = pressure ? Controlled::Pressure : Controlled::Flow;
        seen.target = pressure ? brew.getPumpPressure() : brew.getPumpFlow();
    }
    const bool held = haveShot && seen.started == shotStarted;
    seen.fresh = !held && seen.active && millis() - seen.started <= LATE_START_MS;
    if (seen.fresh)
        copyPlan(brew);
    return seen;
}

// Ends the model's shot, if it is running.
void endShot(uint32_t elapsedMs, Exit exit) {
    if (!store->shot.running())
        return;
    store->shot.finish(elapsedMs, exit);
#ifdef GM_SHOT_VIEW_DEMO
    ESP_LOGI(LOG_TAG, "Shot ended: %lu repaints took %lu ms, the slowest %lu ms", repaints, repaintMs, slowestRepaintMs);
#endif
}

// Brings the model up to date with the brew, as the generated chart's sampling does: on this task, from the
// controller's current values.
void follow(Controller &controller) {
    const Seen seen = see(controller);
    if (!seen.settled)
        return;
    if (seen.fresh) {
        haveShot = true;
        shotStarted = seen.started;
        swiped = false; // a new brew opens on the view the setting names
#ifdef GM_SHOT_VIEW_DEMO
        demoPuck.reset();
        repaints = repaintMs = slowestRepaintMs = 0;
#endif
        store->shot.start(store->plan);
    }
    const bool held = haveShot && seen.brew && seen.started == shotStarted;
    if (!held) {
        endShot(store->shot.nowMs(), Exit::Stopped); // cleared, or replaced by a brew the view did not see start
        if (seen.brew)
            haveShot = false; // the generated screen shows that brew
        return;
    }
    if (!store->shot.running()) {
        store->shot.weigh(seen.weight); // the firmware measures on for a moment after the pump stops
        return;
    }
    const unsigned long now = seen.active || seen.finished == 0 ? millis() : seen.finished;
    const uint32_t elapsedMs = static_cast<uint32_t>(now - seen.started);
    if (!seen.active) {
        endShot(elapsedMs, seen.exit);
        return;
    }
    if (seen.phaseIndex != store->shot.currentPhase())
        store->shot.phaseChanged(seen.phaseIndex, static_cast<uint32_t>(seen.phaseStarted - seen.started));
    const VolumetricMeasurementSource source = controller.getEffectiveScaleSource();
    Reading reading;
    reading.pressure = controller.getCurrentPressure();
    reading.flow = controller.getCurrentPumpFlow();
    reading.controlled = seen.controlled;
    reading.target = seen.target;
    reading.temperature = controller.getCurrentTemp();
    reading.temperatureTarget = controller.getTargetTemp();
    // A weight estimated from pump flow is not what reached the cup: only a scale's weight is shown.
    reading.scale = source == VolumetricMeasurementSource::BLUETOOTH || source == VolumetricMeasurementSource::HARDWARE;
    reading.weight = seen.weight;
#ifdef GM_SHOT_VIEW_DEMO
    demoPuck.step(seen.controlled, seen.target, elapsedMs, reading);
#endif
    store->shot.record(elapsedMs, reading);
}

// The view a brew opens on is the setting's, until the person swipes.
View viewFor(Controller &controller) {
    if (swiped)
        return swipedView;
    return controller.getSettings().getStatusDisplayMode() == STATUS_DISPLAY_GLANCE ? View::Glance : View::Dial;
}

} // namespace

void radial_shot_view::update(Controller &controller, bool chartMode) {
    const bool wanted = chartMode && onStatusScreen();
    if (wanted && canvas == nullptr)
        build();
    if (store == nullptr)
        return;         // no view has ever shown: nothing of it exists and nothing is hidden
    follow(controller); // whatever the setting and the screen, so a shot the view comes back to is whole
    if (canvas == nullptr)
        return;
    lv_obj_t *contents = generatedContents();
    const bool show = wanted && contents != nullptr && haveShot;
    if (show) {
        shownView = viewFor(controller);
        followTheme();
        paintPicture(shownView); // a picture that was hidden is brought up to date here: the painter paints what differs
        refreshTexts(shownView);
        setHidden(check, store->shot.running());
    }
    viewShown = show;
    setHidden(canvas, !show);
    if (contents != nullptr) {
        setHidden(objects.status_dials, show);
        setHidden(contents, show);
    }
}

radial_shot_view::State radial_shot_view::state() {
    State result;
    result.built = store != nullptr && canvas != nullptr;
    if (!result.built)
        return result;
    result.shown = onStatusScreen() && !lv_obj_has_flag(canvas, LV_OBJ_FLAG_HIDDEN);
    result.glance = shownView == View::Glance;
    lv_obj_t *contents = generatedContents();
    result.dialsHidden = objects.status_dials != nullptr && lv_obj_has_flag(objects.status_dials, LV_OBJ_FLAG_HIDDEN);
    result.contentsHidden = contents != nullptr && lv_obj_has_flag(contents, LV_OBJ_FLAG_HIDDEN);
    result.running = store->shot.running();
    result.checkShown = !lv_obj_has_flag(check, LV_OBJ_FLAG_HIDDEN);
    result.cup = store->shown.cup;
    result.fillRow = store->shown.fillRow;
    result.samples = store->shot.samples();
    result.elapsedMs = store->shot.nowMs();
    result.spanMs = store->shot.spanMs();
    result.top = store->shot.top();
    lv_area_t area;
    lv_obj_get_coords(control, &area);
    result.controlX = (area.x1 + area.x2) / 2;
    result.controlY = (area.y1 + area.y2) / 2;
    result.text = store->readout;
    return result;
}
