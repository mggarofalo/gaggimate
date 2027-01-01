#include "TouchGuards.h"

#include <Arduino.h>
#include <display/core/Controller.h>
#include <display/core/TouchGuard.h>
#include <display/main.h>
#include <display/ui/default/DefaultUI.h>
#include <lvgl.h>

namespace touch_guards {

namespace {

constexpr uint32_t WATCH_MS = 50;

bool installed = false;
touch_guard::Press press;
unsigned long shownAt = 0;
lv_obj_t *watchedScreen = nullptr;
bool watchedConfirm = false;

// LVGL calls this with every event the touch screen is about to send, before the widget's own handlers.
void onTouchEvent(lv_indev_drv_t *, uint8_t code) {
    if (code != LV_EVENT_PRESSED && code != LV_EVENT_PRESSING && code != LV_EVENT_RELEASED)
        return;
    lv_indev_t *indev = lv_indev_get_act();
    if (indev == nullptr)
        return;
    lv_point_t point;
    lv_indev_get_point(indev, &point);
    if (code == LV_EVENT_PRESSED)
        press.land(point.x, point.y);
    press.moveTo(point.x, point.y);
    // Resetting the device here is how LVGL ends a press without the click it would send next.
    if (code == LV_EVENT_RELEASED && !press.isTap())
        lv_indev_reset(indev, nullptr);
}

void watch(lv_timer_t *) {
    lv_obj_t *screen = lv_scr_act();
    const bool confirm = controller.getUI() != nullptr && controller.getUI()->isBrewConfirmVisible();
    if (screen != watchedScreen || (confirm && !watchedConfirm))
        shownAt = millis();
    watchedScreen = screen;
    watchedConfirm = confirm;
}

} // namespace

void install() {
    if (installed)
        return;
    installed = true;
    for (lv_indev_t *indev = lv_indev_get_next(nullptr); indev != nullptr; indev = lv_indev_get_next(indev)) {
        if (lv_indev_get_type(indev) != LV_INDEV_TYPE_POINTER)
            continue;
        if (indev->driver->feedback_cb != nullptr) {
            ESP_LOGW("TouchGuards", "The touch driver has its own feedback callback; the travel limit is off");
            continue;
        }
        indev->driver->feedback_cb = onTouchEvent;
    }
    shownAt = millis();
    watchedScreen = lv_scr_act();
    lv_timer_create(watch, WATCH_MS, nullptr);
}

bool settled() { return !installed || touch_guard::settled(millis(), shownAt); }

} // namespace touch_guards
