#include "ModeSwipe.h"

#include <display/core/Controller.h>
#include <display/main.h>
#include <display/ui/default/DefaultUI.h>
#include <display/ui/default/eez/actions.h>
#include <display/ui/default/eez/ui.h>

namespace {

// A mode, its screen, and what a tap on its menu icon calls.
struct ModeScreen {
    int mode;
    ScreensEnum screen;
    void (*show)(lv_event_t *);
};

const ModeScreen MODE_SCREENS[] = {
    {MODE_BREW, SCREEN_ID_BREW_SCREEN, action_on_brew_screen},
    {MODE_STEAM, SCREEN_ID_STEAM_SCREEN, action_on_steam_screen},
    {MODE_WATER, SCREEN_ID_WATER_SCREEN, action_on_water_screen},
    {MODE_GRIND, SCREEN_ID_GRIND_SCREEN, action_on_grind_screen},
};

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

void modeSwipe(lv_event_t *, lv_dir_t direction) {
    if (direction != LV_DIR_LEFT && direction != LV_DIR_RIGHT)
        return;
    if (modeSwipe(direction == LV_DIR_LEFT ? 1 : -1).effect == mode_menu::SwipeEffect::Moved)
        lv_indev_wait_release(lv_indev_get_act()); // the widget under the finger is not clicked as well
}
