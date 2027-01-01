#include "ModeSwipe.h"

#include <display/core/Controller.h>
#include <display/main.h>
#include <display/ui/default/DefaultUI.h>
#include <display/ui/default/eez/actions.h>
#include <display/ui/default/eez/ui.h>

namespace {

// A mode, its screen, what a tap on its menu icon calls, and what the log says when a swipe shows it.
struct ModeScreen {
    int mode;
    ScreensEnum screen;
    void (*show)(lv_event_t *);
    const char *shown;
};

const ModeScreen MODE_SCREENS[] = {
    {MODE_BREW, SCREEN_ID_BREW_SCREEN, action_on_brew_screen, "brew page shown"},
    {MODE_STEAM, SCREEN_ID_STEAM_SCREEN, action_on_steam_screen, "steam page shown"},
    {MODE_WATER, SCREEN_ID_WATER_SCREEN, action_on_water_screen, "water page shown"},
    {MODE_GRIND, SCREEN_ID_GRIND_SCREEN, action_on_grind_screen, "grind page shown"},
};

DragReport report{};

// What a left or right swipe came to, for the log.
const char *made(const mode_menu::SwipeOutcome &outcome) {
    switch (outcome.effect) {
    case mode_menu::SwipeEffect::AtEnd:
        return "no page further";
    case mode_menu::SwipeEffect::NotModePage:
        return "not a mode page, left to LVGL";
    case mode_menu::SwipeEffect::Active:
        return "ignored, something runs";
    case mode_menu::SwipeEffect::Asking:
        return "ignored, the page asks a question";
    case mode_menu::SwipeEffect::Moved:
        break;
    }
    for (const ModeScreen &entry : MODE_SCREENS) {
        if (entry.mode == outcome.mode)
            return entry.shown;
    }
    return "page shown";
}

const ModeScreen *shownEntry() {
    const int screen = eez_flow_get_current_screen();
    for (const ModeScreen &entry : MODE_SCREENS) {
        if (entry.screen == screen)
            return &entry;
    }
    return nullptr;
}

} // namespace

int shownModePage() {
    const ModeScreen *shown = shownEntry();
    return shown == nullptr ? MODE_STANDBY : shown->mode;
}

mode_menu::SwipeOutcome modeSwipe(int step) {
    const ModeScreen *shown = shownEntry();
    DefaultUI *ui = controller.getUI();
    const mode_menu::SwipeOutcome outcome =
        mode_menu::swipeOutcome(ui->offeredModes(), shown == nullptr ? MODE_STANDBY : shown->mode, controller.isActive(),
                                ui->isBrewConfirmVisible() || ui->isFlushPromptVisible(), step);
    if (outcome.effect != mode_menu::SwipeEffect::Moved)
        return outcome;
    for (const ModeScreen &entry : MODE_SCREENS) {
        if (entry.mode == outcome.mode)
            entry.show(nullptr); // the menu's actions do not look at their event
    }
    return outcome;
}

void dragJudged(const touch_guard::Press &press, lv_indev_t *touch) {
    const swipe::Verdict verdict = press.verdict();
    const char *what = "left to LVGL"; // up and down, and a drag still slanting when it lifted
    if (verdict == swipe::Verdict::Pending) {
        what = press.kind() == touch_guard::Press::Kind::Hold ? "held first, no swipe" : "short, no swipe";
    } else if (verdict == swipe::Verdict::Left || verdict == swipe::Verdict::Right) {
        if (lv_indev_get_scroll_obj(touch) != nullptr) {
            what = "ignored, something scrolls";
        } else {
            const mode_menu::SwipeOutcome outcome = modeSwipe(verdict == swipe::Verdict::Left ? 1 : -1);
            what = made(outcome);
            // On a mode page the swipe has the press, whatever came of it: the control under the finger gets nothing
            // more, and PRESS_LOST at the lift.
            if (outcome.effect != mode_menu::SwipeEffect::NotModePage)
                lv_indev_wait_release(touch);
        }
    }
    report = {report.count + 1,   swipe::name(verdict), what,                 press.dx(),          press.dy(),
              press.durationMs(), press.samples(),      press.longestGapMs(), press.judgedAtLift()};
    ESP_LOGI("Swipe", "%s: %s (dx %d, dy %d, %lu ms, %d samples, longest gap %lu ms%s)", report.verdict, report.made, report.dx,
             report.dy, report.ms, report.samples, report.gapMs, report.atLift ? ", judged at the lift" : "");
}

const DragReport &lastDrag() { return report; }
