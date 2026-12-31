## Why

An independent audit of the fork (2026-12-31) and one bench session found three ways the display can fail to keep or show a thermal trip:

- The flight recorder cannot see a write or sync that did not reach flash. The framework's `File::flush()` drops the results of `fflush` and `fsync`, and nothing ever sets the write-error flag the recorder read, so a record on a full or failing filesystem is logged as complete when the flash holds less.
- The display learns of a trip only from the controller's one Error frame. If that frame is lost after its five retries, the display shows a cooling boiler with no reason and writes no record, though every sensor report says the controller has tripped.
- The display's error clears when the display restarts; the controller's does not. Each restart of the display against a controller that is still tripped wrote a new record with no rows from before the trip (seen on the bench: records 2 and 3). Four such restarts delete the one record that holds the two minutes before the real trip.

## What Changes

- **A sync is checked.** After each sync the recorder compares the size the filesystem reports for the record with the bytes it has written. If they differ it closes the record and logs how many bytes were written and how many reached storage.
- **A report that shows a trip is the thermal error.** When a sensor report's diagnostics carry a trip reason, or the over-temperature fault bit, the display acts as if the controller had reported error 4, unless it already holds that error.
- **No record for a trip the display did not see coming.** A record is started only when the ring holds at least one report from before the trip. A trip that was already latched when the link came up is still shown as the error; it writes no record.

Runs on the display only. `PROTOCOL_VERSION` does not change, nor does the wire format, the controller, the record's format or the API. Not a breaking change.

Out of scope:

- The controller-side findings of the same audit (another change).
- Any screen, web page or API field for an incomplete record. The record list already gives the size the filesystem holds.
- Retrying a record that could not be created.
- A controller on stock firmware that sends sensor reports before it resends its error: it gives the display nothing to tell an old trip from a new one, so it can still produce a record without history.

Also in this pull request, without a requirement of its own (a readout for the bench, like the controller's `BLE Host Stack Min Free`): the display logs the least free stack of its BLE host task, its dispatch task and the recorder's task once a minute.

Upstream candidate: no. The diagnostics and the recorder are the fork's.

## Capabilities

### New Capabilities

None.

### Modified Capabilities
- `flight-recorder`: when a record is started, and what the recorder does when storage holds less than it wrote.
- `boiler-telemetry`: the display takes a trip from the diagnostics as the controller's thermal error.

## Impact

- Edited (fork files): `src/display/core/BoilerReport.h`, `src/display/core/FlightRecorder.h`, `src/display/plugins/BoilerTelemetryPlugin.{h,cpp}`, `test/test_flight_recorder/`, `scripts/flight_recorder_simtest.py`, the simulator's mock client and console.
- Edited (upstream files): `src/display/core/Controller.h` and `.cpp` (the error handler becomes a method the plugin can call; one more plugin registered).
- New: `src/display/plugins/StackMonitorPlugin.{h,cpp}`.
- A new display build has to be flashed or installed through the update flow. The controller is not touched.
