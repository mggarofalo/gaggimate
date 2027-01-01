## Why

On 2027-01-01 the boiler reached 195 °C and 12.6 bar with the heater commanded off. The front-panel steam switch feeds mains to the heating element around the relay, so with that switch on the element is live whatever the controller does. The controller tripped at 170 °C and held its relay off for the whole event; the boiler went on heating until the switch was turned off 70 s later. Firmware cannot cut that power. What it did instead was show "Temperature error, restart..." on a small label, the message that on 2026-12-27 was followed by a restart, a second runaway and a blown thermal fuse.

The display has what it needs to notice: the controller reports what it commanded of the heater (the on-fraction in its diagnostics) and what the boiler did. A boiler that climbs while nothing is commanded, by more than the heat already put in can explain, is being heated by something the firmware does not control.

The flight record of that event also lacked what the diagnosis needed most: the state of the steam switch. And the web UI calls the controller's command "Heater Power", which reads as a measurement. Neither board measures the heater's current.

## What Changes

- **The display finds a boiler that heats with the heater commanded off.** A rule in a pure class, replayed in native tests against the machine's own records: the raw temperature is at least 8 °C above anything from 20 s (or 45 s) ago and earlier, after allowing 2 °C for every second the heater was commanded on in the last 40 s (65 s), and it rose as a ramp. Time the display knows nothing about counts as heater on. It works in every mode, standby and a tripped controller included.
- **A finding raises an alarm that stops the display commanding heat.** Running processes stop, the machine goes to standby and stays there, both boiler setpoints are sent as 0, and no process or autotune starts. The alarm is stored, so a restart does not clear it.
- **Only the owner clears it, and only once the boiler has been at rest for two minutes.** By two taps on the touch screen, or from the web UI (the only way on a display without a screen). Nothing else clears it: not time, cooling, a mode change or a restart.
- **The alarm says what to do.** "Heater is not obeying", and under it: turn the steam switch off, unplug the machine if the temperature keeps rising, do not restart it to try again. Shown on a panel that covers the touch screen, on a banner on every page of the web UI, and in the system state of the status frame (error code 100), which the bridge logs.
- **The controller's over-temperature trip no longer says "restart".** Error 4 now reads "Boiler over temperature" with the same instructions, "Temperature sensor error" for a sensor fault and "Autotune stopped: boiler too hot" for an autotune abort, by the trip reason in the diagnostics.
- **The flight record gains the inputs.** Format v2 adds pump power, the brew valve command, the brew and steam switch inputs and the alarm to each line. A record is also started when the alarm is raised (`error=100`). Records in format v1 already on the display stay listed and readable.
- **The status frame gains the inputs**: `io` with the two switch inputs and the valve command, and `uh` while the alarm is up.
- **The heater figures are named for what they are.** The web UI's tile "Heater Power" becomes "Heater Command"; the spec and the record's header say that `heater_on` and `heater_power` are commands, not measurements. No metric or field is renamed.

Runs on the display and in the browser. No controller code changes and `PROTOCOL_VERSION` does not change. Not a breaking change for the protocol. The flight record's format version changes from 1 to 2: a reader that checks the first line for `v1` must accept `v2` (the bridge stores records unread; one test of its simulator pins the line).

What this does not do: it does not cut the heater's power, and at an event like 2027-01-01 it does not warn before the controller's trip. In that event the heater was commanded at full power until 27 s before the trip, and for the 20 s after a cut a boiler that is coasting and a boiler that is still powered read the same. The rule finds it 7.6 s after the trip. It warns early where the heater was already commanded off: in standby, while holding a temperature, and after a trip.

Out of scope:

- Anything on the controller: a second cut-off, a lower trip temperature, reporting switch states at connect (the controller reports a switch only when it changes, so the display does not know one that has not moved since the link came up; proposed separately).
- Measuring the heater's current.
- Telling the owner by push notification or sound.
- The bridge: exporting the new status fields, and accepting `v2` in its simulator test.
- Changing the wiring of the machine, which is the cure.

Upstream candidate: the trip's wording is. The detector needs the fork's diagnostics.

## Capabilities

### New Capabilities
- `uncommanded-heat`: the display finds a boiler that heats with the heater commanded off, latches an alarm that stops it commanding heat, keeps it across restarts until the owner acknowledges it with the boiler at rest, and says what to do, on the touch screen, the web UI and the status frame; and the words for the controller's thermal trip.

### Modified Capabilities
- `flight-recorder`: format v2 with the pump power, the valve command, the switch inputs and the alarm; a record is started by the alarm too; records of any format version are kept.
- `boiler-telemetry`: the heater on-fraction is described as the firmware's command, not a measurement; the display publishes the switch inputs and the valve command as `io`; the web UI's tile is "Heater Command".

## Impact

- New: `src/display/core/UncommandedHeat.h` (the rule and the alarm), `BoilerFault.h` (the words), `UncommandedHeatStore.{h,cpp}` (NVS), `src/display/ui/default/BoilerFaultOverlay.{h,cpp}` (the panel), `test/test_uncommanded_heat/` with the machine's records under `data/`, `web/src/utils/boilerFault.js`, `web/src/components/BoilerFaultBanner.jsx`, `web/test/boiler-fault.test.js`, `scripts/uncommanded_heat_simtest.py`.
- Edited fork files: `src/display/core/BoilerReport.h`, `FlightRecorder.h`, `src/display/plugins/BoilerTelemetryPlugin.{h,cpp}`, `test/test_flight_recorder/`, `scripts/flight_recorder_simtest.py`, `sim/SimConsole.cpp`.
- Edited upstream files: `src/display/core/Controller.h` and `.cpp`, `src/display/plugins/WebSocketHandler.cpp` (two lines of `sys`), `src/display/ui/default/DefaultUI.h` and `.cpp`, `web/src/index.jsx`, `web/src/services/ApiService.js`, `web/src/utils/metricDefinitions.js`, the eight `web/src/locales/*/messages.po`, `docs/websocket-api.yaml`, `sim/comms/MockController.{h,cpp}`, `sim/comms/GaggiMateClient.{h,cpp}`, `sim/README.md`, `platformio.ini` (the new suite in the comment).
- `FORK.md`: the entry under "What differs from upstream".
- About 1.9 KiB more heap for the report ring (4 bytes more for each of 480 reports) and 1.5 KiB for the rule's history.
- A new display build has to be installed through the update flow. Records written before it stay readable.
