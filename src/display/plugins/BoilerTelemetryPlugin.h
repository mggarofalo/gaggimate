#ifndef BOILERTELEMETRYPLUGIN_H
#define BOILERTELEMETRYPLUGIN_H

#include <ArduinoJson.h>
#include <ESPAsyncWebServer.h>
#include <FS.h>
#include <atomic>
#include <display/core/BoilerReport.h>
#include <display/core/FlightRecorder.h>
#include <display/core/Plugin.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <utility>
#include <vector>

// What the display does with each sensor report beyond showing it (openspec/specs/boiler-telemetry and
// flight-recorder):
//  - publishes the controller's diagnostics on the web socket, as `bd` in the fast status frame;
//  - keeps the recent reports in memory and, on a thermal error, writes them to the internal filesystem and appends
//    what follows; serves the records at GET /api/flight-records;
//  - takes a report whose diagnostics show a trip as the controller's thermal error, in case its Error frame was lost.
//  - feeds each report to the display's check for a boiler that heats with the heater commanded off, and starts a
//    record when that raises its alarm.
// The rules are in display/core/BoilerReport.h, FlightRecorder.h and UncommandedHeat.h. This class ties them to the
// controller link, a writer task, LittleFS and the web server. Nothing here waits on the filesystem except the writer
// task and the two HTTP handlers.
class BoilerTelemetryPlugin : public Plugin, private flight_recorder::Sink {
  public:
    void setup(Controller *controller, PluginManager *pluginManager) override;
    void loop() override;

  private:
    // Comms task.
    void onReport(bool present, const boiler_report::Diagnostics &diagnostics);
    void startRecord(int error);
    static void addSwitch(JsonObject &io, const char *key, boiler_report::SwitchInput input);

    // Loop task.
    void addStatus(JsonDocument &status);

    // Web server task.
    void handleRecords(AsyncWebServerRequest *request);

    // Writer task (the simulator has no tasks: loop() does this work there).
    static void writerTask(void *arg);
    void service();
    void prepareStorage();
    // The records, id and size, lowest id first. With `files`, also every file that has a record's name, record or not.
    std::vector<std::pair<uint32_t, size_t>> listRecords(std::vector<flight_recorder::StoredFile> *files = nullptr);

    // flight_recorder::Sink, called by the writer.
    bool begin(flight_recorder::RecordInfo &info) override;
    bool write(const char *data, size_t length) override;
    size_t sync() override;
    void end() override;

    Controller *controller = nullptr;
    boiler_report::LatestDiagnostics latest;
    flight_recorder::Recorder recorder;
    flight_recorder::Writer writer;
    TaskHandle_t task = nullptr;
    File file;
    uint32_t nextId = 1;
    bool firstSync = false;             // writer only: the open record has not been synced yet
    bool storagePrepared = false;       // writer only
    std::atomic<bool> storageOk{false}; // the directory exists and there is room for a record
    bool statusRegistered = false;
};

#endif // BOILERTELEMETRYPLUGIN_H
