// Fork (spec image-rollback): the controller's self-test of a firmware image that booted for the first time after
// an update. The rule is in ImageConfirmation.h; this file gathers what it looks at and acts on its answer.
//
// Nothing here is read by heater control, the over-temperature latch, the ping watchdog or any path that stops the
// outputs, and nothing here writes anything they read.
#include "GaggiMateController.h"

#include <Arduino.h>
#include <RunningImage.h>

using namespace image_rollback;

static constexpr char IMAGE_TAG[] = "ImageRollback";

// On the timer task, CONTROLLER_STARTUP_GUARD_MS after setup() began, unless setup() reached its temperature and
// heater tasks first (it cancels this on the line before it starts them).
static void onStartupGuard() {
    ESP_LOGE(IMAGE_TAG, "Pending image did not finish start-up in %u s: reverting to the previous image",
             static_cast<unsigned>(CONTROLLER_STARTUP_GUARD_MS / 1000));
    if (!running_image::revert())
        ESP_LOGE(IMAGE_TAG, "Not reverted: there is no previous image to return to");
}

void GaggiMateController::armStartupGuard() { running_image::armDeadline(CONTROLLER_STARTUP_GUARD_MS, onStartupGuard); }

void GaggiMateController::beginImageSelfTest() {
    const ImageState state = running_image::state();
    imagePending = state == ImageState::Pending;
    ESP_LOGI(IMAGE_TAG, "Image: %s (slot %s)",
             state == ImageState::RolledBack ? "confirmed, last update rolled back" : imageStateKey(state),
             running_image::slot());
    if (imagePending)
        ESP_LOGI(IMAGE_TAG, "Pending image: confirmed after a %u s session with the display; until then any reset reverts it",
                 static_cast<unsigned>(CONTROLLER_HOLD_MS / 1000));
}

// From the main loop, while the image is pending.
void GaggiMateController::checkPendingImage() {
    const SensorDiagnostics sensor = brewTemperature->diagnostics();
    const float temperature = brewTemperature->read();
    ControllerEvidence evidence;
    evidence.sensorLoopRan = sensorLoopRan(sensor.rawTemperature, sensor.readErrors, temperature);
    evidence.displaySession = displaySession.alive(millis); // reads the clock after the last message's time
    const uint32_t now = millis();
    const ControllerWaiting waiting = controllerWaitingFor(evidence);
    if (!imageHold.observe(waiting == ControllerWaiting::Nothing, now)) {
        if (pendingImageLog.due(now))
            ESP_LOGI(IMAGE_TAG, "Pending image: waiting for %s (%u of %u s)", controllerWaitingText(waiting),
                     static_cast<unsigned>(imageHold.heldFor(now) / 1000), static_cast<unsigned>(CONTROLLER_HOLD_MS / 1000));
        return;
    }
    imagePending = false;
    // Writes the boot-selection sector once: one sector erase and write, as a settings write does.
    if (!running_image::confirm()) {
        ESP_LOGE(IMAGE_TAG, "Confirming the image failed: it stays pending and is replaced at the next reset");
        return;
    }
    _comms.setImageState(gaggimate_ImageState_IMAGE_STATE_CONFIRMED); // for the next SystemInfo; none is sent now
    ESP_LOGI(IMAGE_TAG, "Image confirmed after a %u s session with the display (sensor %s, BLE host stack min free %u of %u)",
             static_cast<unsigned>(CONTROLLER_HOLD_MS / 1000), temperature > 0.0f ? "reading" : "fault",
             static_cast<unsigned>(_comms.bleHostStackMinFree()), static_cast<unsigned>(_comms.bleHostStackSize()));
}
