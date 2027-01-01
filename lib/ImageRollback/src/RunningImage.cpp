#include "RunningImage.h"

#include <esp_ota_ops.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

using image_rollback::ImageState;

namespace {

ImageState readState() {
    const esp_partition_t *running = esp_ota_get_running_partition();
    esp_ota_img_states_t imageState;
    if (running != nullptr && esp_ota_get_state_partition(running, &imageState) == ESP_OK &&
        imageState == ESP_OTA_IMG_PENDING_VERIFY)
        return ImageState::Pending;
    // The slot whose image the bootloader gave up on (aborted) or the firmware marked invalid, until an update
    // overwrites it.
    return esp_ota_get_last_invalid_partition() != nullptr ? ImageState::RolledBack : ImageState::Confirmed;
}

// First used from verifyRollbackLater(), before any other task exists.
std::atomic<ImageState> &cachedState() {
    static std::atomic<ImageState> value{readState()};
    return value;
}

// The deadline: armed once, then either cancelled or fired, whichever claims it first.
enum class Deadline : uint8_t { Idle, Armed, Fired, Cancelled };
std::atomic<Deadline> deadline{Deadline::Idle};
esp_timer_handle_t deadlineTimer = nullptr;
void (*deadlineCallback)() = nullptr; // written before the timer starts, never after

void onTimer(void *) {
    Deadline expected = Deadline::Armed;
    if (!deadline.compare_exchange_strong(expected, Deadline::Fired))
        return; // cancelled first
    deadlineCallback();
    deadline = Deadline::Cancelled; // the callback came back, so the board is staying up
}

} // namespace

// The Arduino core (initArduino, esp32-hal-misc.c) confirms a pending image before setup() unless this returns true.
// This file also defines functions both boards call, so the linker always takes it from the library and this
// definition replaces the core's weak one.
extern "C" bool verifyRollbackLater() {
    (void)cachedState();
    return true;
}

namespace running_image {

ImageState state() { return cachedState().load(); }

const char *slot() {
    const esp_partition_t *running = esp_ota_get_running_partition();
    return running != nullptr ? running->label : "?";
}

bool confirm() {
    // One of confirm() and revert() takes the pending image; the other then does nothing.
    ImageState expected = ImageState::Pending;
    if (!cachedState().compare_exchange_strong(expected, ImageState::Confirmed))
        return false;
    cancelDeadline();
    if (esp_ota_mark_app_valid_cancel_rollback() == ESP_OK)
        return true;
    cachedState() = ImageState::Pending; // flash still says pending, so updates stay refused
    return false;
}

bool revert() {
    ImageState expected = ImageState::Pending;
    if (!cachedState().compare_exchange_strong(expected, ImageState::Confirmed))
        return false;
    // Returns only when no other image can be booted. Flash still says pending then, and so does this.
    esp_ota_mark_app_invalid_rollback_and_reboot();
    cachedState() = ImageState::Pending;
    return false;
}

void armDeadline(uint32_t afterMs, void (*onDeadline)()) {
    Deadline expected = Deadline::Idle;
    if (!pending() || onDeadline == nullptr || !deadline.compare_exchange_strong(expected, Deadline::Armed))
        return;
    deadlineCallback = onDeadline;
    const esp_timer_create_args_t args = {
        .callback = &onTimer,
        .arg = nullptr,
        .dispatch_method = ESP_TIMER_TASK,
        .name = "image_deadline",
        .skip_unhandled_events = false,
    };
    if (esp_timer_create(&args, &deadlineTimer) != ESP_OK ||
        esp_timer_start_once(deadlineTimer, static_cast<uint64_t>(afterMs) * 1000ULL) != ESP_OK)
        deadline = Deadline::Cancelled;
}

void cancelDeadline() {
    Deadline expected = Deadline::Armed;
    if (deadline.compare_exchange_strong(expected, Deadline::Cancelled)) {
        esp_timer_stop(deadlineTimer); // the handle is kept: a few dozen bytes, once
        return;
    }
    // The deadline fired first and its callback is running on the timer task. Wait here until it has restarted
    // the board or come back, so the caller never carries on past a cancel while a restart is on its way.
    while (deadline.load() == Deadline::Fired)
        vTaskDelay(pdMS_TO_TICKS(10));
}

} // namespace running_image
