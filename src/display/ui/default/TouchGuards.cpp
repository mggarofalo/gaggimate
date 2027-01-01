#include "TouchGuards.h"

#include <Arduino.h>
#include <display/core/Controller.h>
#include <display/core/TouchGuard.h>
#include <display/main.h>
#include <display/ui/default/DefaultUI.h>
#include <display/ui/default/ModeSwipe.h>
#include <lvgl.h>

namespace touch_guards {

namespace {

constexpr uint32_t WATCH_MS = 50;

bool installed = false;
touch_guard::Press press;
lv_indev_t *touch = nullptr;                                         // the touch screen
void (*driverRead)(lv_indev_drv_t *, lv_indev_data_t *) = nullptr; // its driver's own read function
unsigned long shownAt = 0;
lv_obj_t *watchedScreen = nullptr;
bool watchedConfirm = false;

// In place of the driver's read function: every sample the touch screen gives, before LVGL makes anything of it.
// LVGL has already named the device it is reading, and looks at wait-for-release first thing when it goes on to
// process the sample, so what is decided here holds for this sample.
void onRead(lv_indev_drv_t *driver, lv_indev_data_t *data) {
    driverRead(driver, data);
    const bool pressed = data->state == LV_INDEV_STATE_PRESSED;
    const touch_guard::Press::Step step =
        press.feed(data->point.x, data->point.y, pressed, lv_tick_get(), touch->driver->long_press_time);
    // A drag is not a hold: while it lasts, LVGL's long-press time never passes. LVGL's gesture and scrolling read
    // none of what this sets.
    if (pressed && press.kind() == touch_guard::Press::Kind::Drag)
        lv_indev_reset_long_press(touch);
    // A press that travelled is not a tap. Waiting for release at the lift makes LVGL send the widget PRESS_LOST where
    // it would have sent RELEASED and the click.
    if (step.lifted && !press.isTap())
        lv_indev_wait_release(touch);
    // What a drag comes to is the mode swipe's to say: when it gets its direction, or at the lift if it never did.
    if (step.decided || (step.lifted && !press.isTap() && !swipe::hasDirection(press.verdict())))
        dragJudged(press, touch);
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
    for (lv_indev_t *indev = lv_indev_get_next(nullptr); indev != nullptr && touch == nullptr; indev = lv_indev_get_next(indev)) {
        if (lv_indev_get_type(indev) == LV_INDEV_TYPE_POINTER)
            touch = indev;
    }
    if (touch == nullptr || touch->driver->read_cb == nullptr) {
        ESP_LOGW("TouchGuards", "No touch screen to watch; the travel limit is off");
        touch = nullptr;
    } else {
        driverRead = touch->driver->read_cb;
        touch->driver->read_cb = onRead;
    }
    shownAt = millis();
    watchedScreen = lv_scr_act();
    lv_timer_create(watch, WATCH_MS, nullptr);
}

bool settled() { return !installed || touch_guard::settled(millis(), shownAt); }

} // namespace touch_guards
