#include "ImageRollbackPlugin.h"

#include <Arduino.h>
#include <Preferences.h>
#include <RunningImage.h>
#include <WiFi.h>
#include <atomic>
#include <display/core/Controller.h>

using namespace image_rollback;

ImageRollbackPlugin ImageRollback;

static constexpr char LOG_TAG[] = "ImageRollback";

// Settings storage. CONTROLLER_KEY: whether the controller was connected when the update that wrote the pending
// image began; written when an update starts, removed by any boot that is not pending. REASON_KEY: what a pending
// image was still waiting for when its deadline reverted it; read by the previous image, removed when the next
// update starts.
static constexpr char NVS_NAMESPACE[] = "imgrollback";
static constexpr char CONTROLLER_KEY[] = "ctrl";
static constexpr char REASON_KEY[] = "why";

// What the pending image is waiting for, for the deadline, which runs on the timer task.
static std::atomic<DisplayWaiting> waitingFor{DisplayWaiting::Startup};

static void removeKey(const char *key) {
    Preferences prefs;
    if (!prefs.begin(NVS_NAMESPACE, false))
        return;
    if (prefs.isKey(key))
        prefs.remove(key);
    prefs.end();
}

// On the timer task, DISPLAY_DEADLINE_MS after setup() began, unless the image was confirmed first.
static void onDeadline() {
    if (!running_image::pending())
        return;
    const DisplayWaiting why = waitingFor.load();
    ESP_LOGE(LOG_TAG, "Pending image not confirmed after %u s (%s): reverting to the previous image",
             static_cast<unsigned>(DISPLAY_DEADLINE_MS / 1000), displayWaitingText(why));
    Preferences prefs;
    if (prefs.begin(NVS_NAMESPACE, false)) {
        prefs.putInt(REASON_KEY, static_cast<int>(why));
        prefs.end();
    }
    if (!running_image::revert())
        ESP_LOGE(LOG_TAG, "Not reverted: the image was confirmed first, or there is no previous image to return to");
}

void ImageRollbackPlugin::armDeadline() { running_image::armDeadline(DISPLAY_DEADLINE_MS, onDeadline); }

void ImageRollbackPlugin::setup(Controller *_controller, PluginManager *pluginManager) {
    controller = _controller;
    const ImageState state = running_image::state();
    pending = state == ImageState::Pending;
    ESP_LOGI(LOG_TAG, "Image: %s (slot %s)",
             state == ImageState::RolledBack ? "confirmed, last update rolled back" : imageStateKey(state),
             running_image::slot());

    {
        Preferences prefs;
        if (prefs.begin(NVS_NAMESPACE, true)) {
            if (pending)
                controllerRequired = prefs.getBool(CONTROLLER_KEY, false);
            if (state == ImageState::RolledBack)
                storedRevertReason = displayWaitingFromStored(static_cast<uint8_t>(prefs.getInt(REASON_KEY, 0)));
            prefs.end();
        }
    }
    if (!pending)
        removeKey(CONTROLLER_KEY); // so an image that gets here some other way never finds a stale flag
    if (state == ImageState::RolledBack && storedRevertReason != DisplayWaiting::Nothing)
        ESP_LOGW(LOG_TAG, "The last update reverted itself: %s", displayWaitingText(storedRevertReason));
    if (pending)
        ESP_LOGI(LOG_TAG,
                 "Pending image: confirmed after an update check, with Wi-Fi%s, held %u s; reverts itself %u s after start-up",
                 controllerRequired ? " and the controller" : "", static_cast<unsigned>(DISPLAY_HOLD_MS / 1000),
                 static_cast<unsigned>(DISPLAY_DEADLINE_MS / 1000));

    // WebUIPlugin triggers this after each update check with whether it read a version.
    pluginManager->on("ota:update:checked", [this](Event const &event) {
        if (event.getInt("ok") != 0)
            updateCheckSucceeded = true;
    });
    // An update is starting (a refused one triggers nothing). What its image will need is recorded now.
    // A controller-only update writes no display image, so it leaves the last display rollback's reason alone.
    pluginManager->on("ota:update:start", [this](Event const &event) {
        if (event.getString("component") == "controller")
            return;
        Preferences prefs;
        if (!prefs.begin(NVS_NAMESPACE, false))
            return;
        prefs.putBool(CONTROLLER_KEY, controller->getClientController()->isConnected());
        if (prefs.isKey(REASON_KEY))
            prefs.remove(REASON_KEY);
        prefs.end();
    });
}

void ImageRollbackPlugin::loop() {
    if (!pending)
        return;
    DisplayEvidence evidence;
    evidence.tasksRunning = controller->isTaskHealthy();
#ifndef GAGGIMATE_HEADLESS
    evidence.tasksRunning = evidence.tasksRunning && controller->getUI()->isTaskHealthy();
#endif
    evidence.wifiHasAddress = WiFi.status() == WL_CONNECTED;
    evidence.updateCheckSucceeded = updateCheckSucceeded;
    evidence.controllerRequired = controllerRequired;
    evidence.controllerConnected = controller->getClientController()->isConnected();

    const DisplayWaiting waiting = displayWaitingFor(evidence);
    waitingFor = waiting == DisplayWaiting::Nothing ? DisplayWaiting::Hold : waiting;
    const unsigned long now = millis();
    if (hold.observe(waiting == DisplayWaiting::Nothing, now)) {
        confirm(now);
        return;
    }
    if (now - lastLog >= PENDING_LOG_INTERVAL_MS) {
        lastLog = now;
        ESP_LOGI(LOG_TAG, "Pending image: %s (held %u of %u s, %u s since start-up)", displayWaitingText(waitingFor.load()),
                 static_cast<unsigned>(hold.heldFor(now) / 1000), static_cast<unsigned>(DISPLAY_HOLD_MS / 1000),
                 static_cast<unsigned>(now / 1000));
    }
}

void ImageRollbackPlugin::confirm(unsigned long now) {
    pending = false;
    // False when the deadline got there first; the board is then restarting, or has nothing to return to.
    if (!running_image::confirm()) {
        ESP_LOGE(LOG_TAG, "Confirming the image failed: it stays pending and is replaced at the next reset");
        return;
    }
    removeKey(CONTROLLER_KEY);
    ESP_LOGI(LOG_TAG, "Image confirmed %u s after start-up: update check ok, Wi-Fi up, tasks running, controller %s, held %u s",
             static_cast<unsigned>(now / 1000), controllerRequired ? "connected" : "not required",
             static_cast<unsigned>(DISPLAY_HOLD_MS / 1000));
}
