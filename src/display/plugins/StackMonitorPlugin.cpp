#include "StackMonitorPlugin.h"

#include <Arduino.h>
#ifndef GAGGIMATE_SIM
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#endif

static constexpr char LOG_TAG[] = "StackMonitor";

#ifndef GAGGIMATE_SIM
// Bytes; -1 when no task has that name. Looked up by name each time: these tasks belong to other code, and a handle
// kept from an earlier call would dangle if one of them were ever deleted.
static int minFree(const char *taskName) {
    const TaskHandle_t task = xTaskGetHandle(taskName);
    return task == nullptr ? -1 : static_cast<int>(uxTaskGetStackHighWaterMark(task));
}
#endif

void StackMonitorPlugin::loop() {
    const unsigned long now = millis();
    if (now - lastReport < PERIOD_MS)
        return;
    lastReport = now;
#ifndef GAGGIMATE_SIM // the simulator has no tasks
    ESP_LOGI(LOG_TAG, "Stack min free: nimble_host %d, GmDispatch %d, FlightRecorder %d, DefaultUI::loop %d",
             minFree("nimble_host"), minFree("GmDispatch"), minFree("FlightRecorder"), minFree("DefaultUI::loop"));
#endif
}
