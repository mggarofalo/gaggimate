#include "BoilerTelemetryPlugin.h"

#include <LittleFS.h>
#include <algorithm>
#include <ctime>
#include <display/core/Controller.h>
#include <display/core/PluginManager.h>
#include <display/plugins/WebSocketHandler.h>
#include <display/util/mathutils.h>
#include <version.h>

static constexpr char LOG_TAG[] = "BoilerTelemetry";
static constexpr char RECORD_DIR[] = "/fr";        // always the internal filesystem: an SD card can be missing
static constexpr uint32_t WRITER_PERIOD_MS = 1000; // how often reports after the trip are appended and synced
static constexpr uint32_t WRITER_STACK = 8192;
static constexpr time_t CLOCK_IS_SET = 1700000000; // any time before late 2023 means the clock was never set

static_assert(flight_recorder::THERMAL_ERROR == ERROR_CODE_RUNAWAY, "the recorder triggers on the thermal error");
static_assert(flight_recorder::UNCOMMANDED_HEAT == uncommanded_heat::ERROR_CODE, "and on the display's own finding");

static String recordPath(uint32_t id) { return String(RECORD_DIR) + "/" + flight_recorder::fileName(id).c_str(); }

// From the file's first bytes; reads them.
static bool holdsRecord(File &file) {
    char head[sizeof(flight_recorder::FORMAT_LINE)];
    return flight_recorder::holdsRecord(head, file.read(reinterpret_cast<uint8_t *>(head), sizeof(head)));
}

void BoilerTelemetryPlugin::setup(Controller *_controller, PluginManager *pluginManager) {
    controller = _controller;
    controller->getClientController()->onBoilerDiagnostics([this](bool present, float rawTemperature, float setpoint,
                                                                  float heaterOnFraction, uint32_t faults, uint32_t tripReason,
                                                                  float peakSinceTrip) {
        boiler_report::Diagnostics diagnostics;
        if (present) {
            diagnostics.rawTemperature = rawTemperature;
            diagnostics.setpoint = setpoint;
            diagnostics.heaterOnFraction = heaterOnFraction;
            diagnostics.peakSinceTrip = peakSinceTrip;
            diagnostics.faults = static_cast<uint8_t>(faults);
            diagnostics.tripReason = static_cast<uint8_t>(tripReason);
        }
        onReport(present, diagnostics);
    });
    pluginManager->on("controller:error", [this](Event const &) { startRecord(controller->getError()); });
    pluginManager->on("webui:ws:register", [this](Event const &event) {
        auto *ws = event.getPointer<WebSocketHandler>("ws");
        if (ws == nullptr || statusRegistered)
            return;
        statusRegistered = true;
        ws->registerStatusProvider([this](JsonDocument &status) { addStatus(status); });
        // The web UI's way to acknowledge the uncommanded-heat alarm: the only way on a display without a screen.
        ws->registerRequestHandler("req:boiler-fault:ack", [this, ws](uint32_t clientId, JsonDocument &request) {
            const uncommanded_heat::Ack result = controller->acknowledgeUncommandedHeat();
            JsonDocument response;
            response["tp"] = "res:boiler-fault:ack";
            response["rid"] = request["rid"];
            response["success"] = result == uncommanded_heat::Ack::Cleared;
            if (const char *reason = uncommanded_heat::reason(result))
                response["reason"] = reason;
            ws->sendJson(clientId, response);
        });
    });
    pluginManager->on("webui:server:register", [this](Event const &event) {
        auto *server = event.getPointer<AsyncWebServer>("server");
        if (server != nullptr)
            server->on("/api/flight-records", HTTP_ANY, [this](AsyncWebServerRequest *request) { handleRecords(request); });
    });
#ifndef GAGGIMATE_SIM
    // Priority 1 on core 0, below the comms task (11) and the control logic (3); the touch screen's task runs on core 1.
    // Writing a record delays none of them.
    if (xTaskCreatePinnedToCore(writerTask, "FlightRecorder", WRITER_STACK, this, 1, &task, 0) != pdPASS) {
        task = nullptr;
        ESP_LOGE(LOG_TAG, "No writer task: flight records are off");
    }
#endif
}

void BoilerTelemetryPlugin::loop() {
#ifdef GAGGIMATE_SIM // no tasks in the simulator: the writer's work is done here
    if (!storagePrepared)
        prepareStorage();
    service();
#endif
}

// One report: the values the display has just published, plus the controller's diagnostics when it sent them.
void BoilerTelemetryPlugin::onReport(bool present, const boiler_report::Diagnostics &diagnostics) {
    boiler_report::Report report;
    report.ms = millis();
    report.mode = static_cast<uint8_t>(controller->getMode());
    report.temperature = controller->getCurrentTemp();
    report.target = controller->getTargetTemp();
    report.pressure = controller->getCurrentPressure();
    report.heaterPower = controller->getCurrentHeaterPower();
    report.pumpPower = boiler_report::wholePercent(controller->getCurrentPumpPower());
    report.brewSwitch = controller->getSwitchInput(0);
    report.steamSwitch = controller->getSwitchInput(1);
    report.valveOpen = controller->isBrewValveCommandedOpen();
    report.hasDiagnostics = present;
    report.diagnostics = diagnostics;
    // The display's own finding is made from these reports: the one that raises the alarm already shows it.
    const bool raised = controller->getUncommandedHeat().add(report);
    report.alarm = static_cast<uint8_t>(controller->getUncommandedHeat().alarm());
    latest.set(present, diagnostics, report.ms);
    recorder.add(report);
    controller->getAutotuneStart().add(report);
    // The controller says it has tripped. Its Error frame is sent once, with retries, and can be lost; the reports keep
    // coming. The handler ignores an error the display already holds, and this is the task the Error frame arrives on.
    if (present && diagnostics.tripReason != 0)
        controller->setTripReason(diagnostics.tripReason);
    if (present && boiler_report::showsTrip(diagnostics))
        controller->onControllerError(ERROR_CODE_RUNAWAY);
    if (raised) {
        startRecord(uncommanded_heat::ERROR_CODE); // first: raising it tells the plugins of an error, this one included
        controller->onUncommandedHeat();
    }
}

// `error` was raised, by the controller or by the display itself: if it is one that starts a record, keep what led
// to it.
void BoilerTelemetryPlugin::startRecord(int error) {
    if (!flight_recorder::startsRecord(error))
        return;
    switch (recorder.trip(millis(), error)) {
    case flight_recorder::Trip::AlreadyRecording:
        return;
    case flight_recorder::Trip::NoHistory:
        ESP_LOGW(LOG_TAG, "Error %d with no report from before it: no flight record", error);
        return;
    case flight_recorder::Trip::Started:
        break;
    }
    ESP_LOGW(LOG_TAG, "Error %d: writing a flight record", error);
#ifndef GAGGIMATE_SIM
    if (task != nullptr)
        xTaskNotifyGive(task); // write now, not at the writer's next period
#endif
}

void BoilerTelemetryPlugin::addStatus(JsonDocument &status) {
    // What the display makes of the boiler before a PID autotune; the web UI shows it and the display refuses on it.
    status["ats"] = autotune_start::name(controller->getAutotuneStart().verdict(millis()));
    // The inputs and the valve as the display holds them. A switch is null until the controller has reported it: it
    // reports a switch when it changes, so the display does not know one that has not moved since the link came up.
    JsonObject io = status["io"].to<JsonObject>();
    addSwitch(io, "bs", controller->getSwitchInput(0));
    addSwitch(io, "ss", controller->getSwitchInput(1));
    io["v"] = controller->isBrewValveCommandedOpen() ? 1 : 0;
    // The display's own alarm, while it is up: whether it can be acknowledged, in how many seconds once the boiler
    // is at rest, and whether that is only because the display has no reading to check.
    const uncommanded_heat::Status alarm = controller->getUncommandedHeat().status(millis());
    if (alarm.latched) {
        JsonObject uh = status["uh"].to<JsonObject>();
        uh["ack"] = alarm.canAcknowledge ? 1 : 0;
        uh["w"] = alarm.waitSeconds;
        uh["u"] = alarm.unread ? 1 : 0;
    }
    boiler_report::Diagnostics d;
    if (!latest.get(millis(), &d))
        return;
    JsonObject bd = status["bd"].to<JsonObject>();
    bd["rt"] = round_to(d.rawTemperature, 2);
    bd["sp"] = round_to(d.setpoint, 2);
    bd["on"] = round_to(d.heaterOnFraction, 3);
    bd["f"] = d.faults;
    bd["tr"] = d.tripReason;
    bd["pk"] = round_to(d.peakSinceTrip, 2);
}

void BoilerTelemetryPlugin::addSwitch(JsonObject &io, const char *key, boiler_report::SwitchInput input) {
    if (input == boiler_report::SwitchInput::Unknown)
        io[key] = nullptr;
    else
        io[key] = input == boiler_report::SwitchInput::On ? 1 : 0;
}

void BoilerTelemetryPlugin::handleRecords(AsyncWebServerRequest *request) {
    if (request->method() != HTTP_GET) {
        request->send(405);
        return;
    }
    if (controller->isUpdating()) {
        request->send(503, "text/plain", "Update in progress");
        return;
    }
    if (!request->hasArg("id")) {
        String body;
        for (const auto &record : listRecords())
            body += String(record.first) + "," + String(static_cast<unsigned long>(record.second)) + "\n";
        request->send(200, "text/plain", body);
        return;
    }
    uint32_t id = 0;
    if (!flight_recorder::parseId(request->arg("id").c_str(), &id)) {
        request->send(400, "text/plain", "Bad id");
        return;
    }
    const String path = recordPath(id);
    File file = LittleFS.open(path); // a file that holds no record (a trip cut off before its first sync) is not one
    const bool found = file && !file.isDirectory() && holdsRecord(file);
    file.close();
    if (!found) {
        request->send(404, "text/plain", "No such record");
        return;
    }
    request->send(LittleFS, path, "text/csv");
}

void BoilerTelemetryPlugin::writerTask(void *arg) {
#ifndef GAGGIMATE_SIM
    auto *plugin = static_cast<BoilerTelemetryPlugin *>(arg);
    plugin->prepareStorage();
    while (true) {
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(WRITER_PERIOD_MS)); // woken early by a trip
        plugin->service();
    }
#else
    (void)arg;
#endif
}

void BoilerTelemetryPlugin::service() {
    const bool wasOpen = writer.isOpen();
    writer.service(recorder, *this);
    if (wasOpen && !writer.isOpen())
        prepareStorage(); // the record is closed: prune and get ready for the next one
}

// Everything slow that a new record needs, done ahead of the trip: the directory, the old records, the next number
// and the free space.
void BoilerTelemetryPlugin::prepareStorage() {
    storagePrepared = true;
    storageOk = false;
    if (!LittleFS.exists(RECORD_DIR) && !LittleFS.mkdir(RECORD_DIR)) {
        ESP_LOGE(LOG_TAG, "Cannot create %s: flight records are off", RECORD_DIR);
        return;
    }
    std::vector<flight_recorder::StoredFile> files;
    listRecords(&files);
    const auto plan = flight_recorder::housekeeping(files);
    nextId = plan.nextId;
    for (const uint32_t id : plan.remove) {
        if (!LittleFS.remove(recordPath(id)))
            ESP_LOGW(LOG_TAG, "Cannot delete record %lu", static_cast<unsigned long>(id));
    }
    const size_t total = LittleFS.totalBytes();
    const size_t used = LittleFS.usedBytes();
    const size_t freeBytes = total > used ? total - used : 0;
    storageOk = flight_recorder::enoughSpace(freeBytes);
    if (!storageOk)
        ESP_LOGW(LOG_TAG, "Only %u bytes free: flight records are off", static_cast<unsigned>(freeBytes));
}

std::vector<std::pair<uint32_t, size_t>> BoilerTelemetryPlugin::listRecords(std::vector<flight_recorder::StoredFile> *files) {
    std::vector<std::pair<uint32_t, size_t>> records;
    File dir = LittleFS.open(RECORD_DIR);
    if (!dir || !dir.isDirectory())
        return records;
    for (File entry = dir.openNextFile(); entry; entry = dir.openNextFile()) {
        uint32_t id = 0;
        if (!entry.isDirectory() && flight_recorder::parseFileName(entry.name(), &id)) {
            const bool record = holdsRecord(entry);
            if (record)
                records.emplace_back(id, entry.size());
            if (files != nullptr)
                files->push_back({id, record});
        }
        entry.close();
    }
    std::sort(records.begin(), records.end());
    return records;
}

bool BoilerTelemetryPlugin::begin(flight_recorder::RecordInfo &info) {
    if (!storageOk)
        return false;
    file = LittleFS.open(recordPath(nextId), FILE_WRITE);
    if (!file) {
        ESP_LOGE(LOG_TAG, "Cannot create record %lu", static_cast<unsigned long>(nextId));
        return false;
    }
    info.id = nextId;
    firstSync = true;
    info.offset = controller->getSettings().getTemperatureOffset();
    info.firmware = BUILD_GIT_VERSION;
    const time_t now = time(nullptr);
    struct tm utc{};
    char text[24];
    if (now > CLOCK_IS_SET && gmtime_r(&now, &utc) != nullptr && strftime(text, sizeof(text), "%Y-%m-%dT%H:%M:%SZ", &utc) > 0)
        info.utc = text;
    return true;
}

bool BoilerTelemetryPlugin::write(const char *data, size_t length) {
    return file.write(reinterpret_cast<const uint8_t *>(data), length) == length;
}

// File::flush() calls fflush and fsync and drops both results, and nothing sets the file's write-error flag. The size
// is the one honest answer: it is read from the file's directory entry, which LittleFS rewrites only when a sync
// commits (FORK.md names the sources).
size_t BoilerTelemetryPlugin::sync() {
    file.flush();
    const size_t stored = file.size();
    if (firstSync) { // the write that matters: until it returns, a power cut leaves an empty file
        firstSync = false;
        ESP_LOGI(LOG_TAG, "Flight record %lu: first sync stored %u bytes, %lu ms after the trip",
                 static_cast<unsigned long>(nextId), static_cast<unsigned>(stored),
                 static_cast<unsigned long>(millis() - recorder.tripMs()));
    }
    return stored;
}

void BoilerTelemetryPlugin::end() {
    file.close();
    const auto id = static_cast<unsigned long>(nextId);
    const auto written = static_cast<unsigned>(writer.bytesWritten());
    if (writer.lostData())
        ESP_LOGE(LOG_TAG, "Flight record %lu is incomplete: %u bytes written, %u reached storage", id, written,
                 static_cast<unsigned>(writer.bytesStored()));
    else
        ESP_LOGI(LOG_TAG, "Flight record %lu closed after %u bytes", id, written);
}
