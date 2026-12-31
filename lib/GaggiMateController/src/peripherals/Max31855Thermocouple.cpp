#include "Max31855Thermocouple.h"
#include <Arduino.h>
#include <SPI.h>
#include <freertos/FreeRTOS.h>

Max31855Thermocouple::Max31855Thermocouple(const int csPin, const int misoPin, const int sckPin,
                                           const temperature_callback_t &callback,
                                           const temperature_error_callback_t &error_callback)
    : taskHandle(nullptr), csPin(csPin), misoPin(misoPin), sckPin(sckPin) {
    max31855 = new MAX31855(csPin, misoPin, sckPin);
    this->callback = callback;
    this->error_callback = error_callback;
}

float Max31855Thermocouple::read() { return readings.temperature(); }

bool Max31855Thermocouple::isErrorState() { return readings.isErrorState(); }

void Max31855Thermocouple::setup() {
    // Software SPI on our own pins; starting the hardware bus would claim GPIO11-13, which carry the display UART.
    pinMode(csPin, OUTPUT);
    digitalWrite(csPin, HIGH);
    max31855->begin();
    max31855->setSPIspeed(1000000);

    xTaskCreate(monitorTask, "Max31855Thermocouple::monitor", PERIPHERAL_TASK_STACK, this, 1, &taskHandle);
}

void Max31855Thermocouple::loop() {
    runThermocoupleCycle(
        readings,
        [this]() {
            float temp;
            int status = max31855->read();
            if (status != STATUS_OK) {
                ESP_LOGE(LOG_TAG, "Failed to read temperature: %d\n", status);
                temp = 0.0f;
            } else {
                temp = max31855->getTemperature();
            }

            if (temp <= 0.0f) {
                ESP_LOGE(LOG_TAG, "Temperature reported below 0°C: %.2f\n", temp);
            }
            return temp;
        },
        [this](float filtered) {
            ESP_LOGV(LOG_TAG, "Updated temperature: %2f\n", filtered);
            callback(filtered);
        },
        [this]() {
            // Fork: this runs four times a second for as long as the fault holds, which is until restart. Say which
            // of the two it is, when it appears and then every FAULT_LOG_INTERVAL_MS.
            const uint32_t now = millis();
            if (readings.sensorFailed()) {
                if (sensorFailedLog.due(now))
                    ESP_LOGE(LOG_TAG, "Thermocouple failed: %d of the last %d reads failed. It is not read again until restart.",
                             readings.failedReads(), MAX31855_ERROR_WINDOW);
            } else if (overTemperatureLog.due(now)) {
                ESP_LOGE(LOG_TAG,
                         "Over-temperature latch is tripped (limit %.0f°C) and holds until restart. Temperature now: %.2f, "
                         "peak since the trip: %.2f",
                         MAX_SAFE_TEMP, readings.filteredTemperature(), readings.diagnostics().peakSinceTrip);
            }
            error_callback();
        });
}

[[noreturn]] void Max31855Thermocouple::monitorTask(void *arg) {
    TickType_t lastWake = xTaskGetTickCount();
    auto *thermocouple = static_cast<Max31855Thermocouple *>(arg);
    while (true) {
        thermocouple->loop();
        xTaskDelayUntil(&lastWake, pdMS_TO_TICKS(MAX31855_UPDATE_INTERVAL));
    }
}
