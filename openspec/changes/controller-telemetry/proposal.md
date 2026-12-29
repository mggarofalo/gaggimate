## Why

On 2026-12-27 the boiler overshot its steam target twice and tripped error 4 (over temperature) both times. The data cannot say what the heater was doing or how hot the boiler got:

- After the trip the thermocouple loop stops reading (`Max31855Thermocouple.cpp`, the same in stock), so the published temperature freezes at the first sample over 170 °C. Nobody knows the peak.
- The published heater power is the last PID output. It is not cleared in standby or after a trip, so it shows power the heater is not getting.
- Nothing says whether the heater pin was really driven, what setpoint the controller held, or why it tripped.

The next overshoot should be diagnosable from data. The owner agreed to controller firmware that sends telemetry and can flash the controller this week.

## What Changes

- **Keep measuring after an over-temperature trip.** The thermocouple loop keeps reading and filtering, so the published temperature follows the boiler. The trip itself is unchanged: it latches until power-off, the outputs go off and stay off, and commands stay blocked. A falling reading clears nothing.
- **Diagnostics on the sensor report.** `SensorData` gains one optional field, `diagnostics` (tag 18), a `BoilerDiagnostics` message for the brew boiler: the latest unfiltered sensor sample, the setpoint the controller holds, the measured fraction of time the heater pin was driven on over the last four reports (about one second), fault bits, the reason for the trip, and the highest temperature since the trip.
- **Honest heater power.** The published heater power is 0 whenever the heater is not regulating (no setpoint, sensor in error, after a trip). While regulating or autotuning it is the control output, as before.
- The display decodes the new field and ignores it for now.

Runs on the controller, plus the protocol both boards share. `PROTOCOL_VERSION` does not change (it stays 16): the field is optional, an older decoder skips it, and a newer decoder finds it absent in an older report. A native test proves both directions against the generated code of stock `v1.10.0` and the real nanopb sources. Either board can therefore run stock while the other runs the fork.

Tested without the machine: `pio test -e native` covers the reading loop's rules, the latch, the on-time meter, the reported power and the wire compatibility; `pio run -e controller` builds the image. On a bench board with no mains the owner then checks a real trip by warming the thermocouple tip (checklist in the pull request). A fork-only controller build is not offered over the air (`lib/OTA/src/ControllerUpdatePolicy.h`); the owner flashes it over USB.

Out of scope:

- The display's recorder, any UI, the web API or the bridge. The display only has to keep working.
- Any change to the trip threshold, the error code, steam control or the PID.
- A recorder on the controller, a new message type, a new error code, PID terms.
- The dual boiler's thermistors: they report no raw sample and no peak, and all their failures as a sensor fault.

Upstream candidate: the keep-measuring change and the honest heater power, yes, each as its own commit. The diagnostics field is the fork's.

## Capabilities

### New Capabilities
- `boiler-telemetry`: what the controller measures and reports about the boiler's sensor and heater, including during and after a trip.

### Modified Capabilities

None.

## Impact

- New: `lib/GaggiMateController/src/peripherals/ThermocoupleReadings.h`, `HeaterTelemetry.h`, `BoilerDiagnostics.h`; `test/test_thermocouple_readings/`, `test/test_heater_telemetry/`, `test/test_boiler_diagnostics/`, `test/test_sensor_data_compat/` (with a copy of stock `v1.10.0`'s protocol definition).
- Edited upstream files: `lib/NanoPbComm/proto/gaggimate.proto`; `lib/GaggiMateController/src/peripherals/Max31855Thermocouple.{h,cpp}`, `TemperatureSensor.h`, `Heater.{h,cpp}`; `lib/GaggiMateController/src/GaggiMateController.{h,cpp}`; `platformio.ini` (the native environment generates the protocol and builds nanopb).
- Edited fork file: `OverTemperatureLatch.h` (the peak since the trip) and its suite.
- Each `Payload` held in RAM grows from 104 to 124 bytes on both boards (a `Frame` from 636 to 756); a sensor frame grows by at most 27 bytes on the wire (64 to 91 for a single boiler), against a limit of 244.
- `FORK.md`: the new paths and edited files.
