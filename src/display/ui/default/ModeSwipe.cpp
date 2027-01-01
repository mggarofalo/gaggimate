#include "ModeSwipe.h"

#include <display/core/Controller.h>
#include <display/core/ModeMenu.h>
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

void modeSwipe(lv_event_t *e, lv_dir_t direction) {
    if (direction != LV_DIR_LEFT && direction != LV_DIR_RIGHT)
        return;
    const ModeScreen *shown = shownEntry();
    if (shown == nullptr)
        return;
    DefaultUI *ui = controller.getUI();
    if (controller.isActive() || ui->isBrewConfirmVisible() || ui->isFlushPromptVisible())
        return;
    const int target = mode_menu::afterSwipe(ui->offeredModes(), shown->mode, direction == LV_DIR_LEFT ? 1 : -1);
    for (const ModeScreen &entry : MODE_SCREENS) {
        if (entry.mode == target && &entry != shown) {
            lv_indev_wait_release(lv_indev_get_act()); // the widget under the finger is not clicked as well
            entry.show(e);
        }
    }
}
