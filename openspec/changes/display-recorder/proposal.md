## Why

On 2026-12-27 the boiler overshot its steam target twice and tripped error 4 (over temperature). The controller can now say what the sensor and the heater were doing (`SensorData.diagnostics`, spec `boiler-telemetry`), but the display drops those values, so nothing outside the machine can read them. And in the incident the power was cut 7 s after the first trip: whatever the display held in memory was lost, and the bridge on the network samples too slowly to show the seconds that matter.

Until the repaired machine has produced data, the steam target should also stay well below where it overshot.

## What Changes

- **Diagnostics on the web socket.** When a sensor report carries diagnostics, the display keeps them and adds them to the fast `evt:status` frame on `/ws` as the object `bd`, with the controller's own values (not corrected by the display's temperature offset). The object is absent when the controller sends none, as stock controller firmware does.
- **Flight recorder.** The display keeps the last 480 sensor reports (120 s at four a second) in memory. When the controller reports a thermal error (error 4) it writes them to a file on its internal filesystem at once, then appends each further report for up to 180 s. Four records are kept; the oldest is deleted once a newer one is complete. Records are read over two new routes under `/api/`, which client pairing protects like every other.
- **Temporary steam cap.** The steam target in use is at most 130 °C as displayed (before the offset is added), one constant in `TemperatureLimits.h`. A stored setting above the cap is limited when it is read and is not rewritten.

Runs on the display only. `PROTOCOL_VERSION` does not change and neither does the controller or the protocol definition. Not a breaking change: a stock controller sends no diagnostics and everything else works as before.

Out of scope:

- Any screen or web page for the records or the diagnostics.
- The bridge that reads the new keys (another repository).
- Any change to when the controller trips, to steam control or to the PID.
- Deleting records over the API.

Upstream candidate: no. The diagnostics are the fork's, and the cap is temporary.

## Capabilities

### New Capabilities
- `flight-recorder`: the record of sensor reports the display writes to its own storage around a thermal error, and how it is read.

### Modified Capabilities
- `boiler-telemetry`: the display publishes the controller's diagnostics on `/ws`.
- `boiler-temperature-limits`: the steam target is capped at 130 °C for now.

## Impact

- New: `src/display/core/BoilerReport.h`, `src/display/core/FlightRecorder.h`, `src/display/plugins/BoilerTelemetryPlugin.{h,cpp}`, `test/test_flight_recorder/`, `scripts/flight_recorder_simtest.py`.
- Edited: `lib/NanoPbComm/src/GaggiMateClient.{h,cpp}` (one more callback), `src/display/core/Controller.cpp` (registers the plugin), `src/display/core/TemperatureLimits.h`, `src/display/core/Settings.{h,cpp}` and `Controller.cpp` (steam target call sites), the simulator's mock client and console.
- Storage: at most 480 KiB of the display's 3.4 MB filesystem (five records of 96 KiB while the fifth is open; a typical record is about 70 KB); about 21 KB of RAM for the ring.
- A new display build has to be flashed or installed through the update flow. The controller is not touched.
