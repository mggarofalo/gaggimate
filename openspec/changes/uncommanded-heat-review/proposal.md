## Why

An independent review of the uncommanded-heat change (PR #31, before it merged) found one fault that loses the alarm and several roads to an alarm that nothing can clear:

1. After 24.9 days of uptime the alarm is not written to storage, nor is its acknowledgement. The retry timer compared times with a signed 32-bit difference against a time that was never set. An owner who unplugs the machine, as the alarm says to, then starts it without the alarm.
2. One second without a valid reading restarts the two-minute count that an acknowledgement needs. A 1.5 s stall of the link every 110 s or less means the alarm can never be acknowledged.
3. Two upward steps of the sensor that total 8 °C are a finding. The ramp test looks at one place half-way back, and any two-level pattern passes it.
4. A display rolled back to the current release deletes the new flight records at its first start, because that release accepts only a first line that says `v1`.
5. A restored alarm can never be acknowledged beside a controller that sends no diagnostics, with a sensor in its error state or with no link: the boiler is never shown at rest.
6. During an update or an autotune the web UI shows no banner for a boiler fault, because the banner is tied to the system state `error`.

## What Changes

- **The alarm is stored whatever the uptime.** When to write, and when to try again after a write that failed, moves into a pure class with a native test across the 24.9-day mark.
- **A second the display cannot judge pauses the count; it no longer starts it again.** Only a second in which the boiler is seen to rise starts it again.
- **A rise faster than a heater can make is not counted.** What a second's reading rises beyond 2 °C is a jump of the sensor and is taken off the rise a finding is judged by. A heater at full power moves the reading 1.1 to 1.3 °C a second.
- **An alarm the display cannot check can still be acknowledged.** After 120 s in which the display could not judge the boiler at all, the acknowledgement is accepted, and the panel and the banner say that the boiler's temperature cannot be read and to make sure it has cooled.
- **The flight record's first line says `v1` again.** The five columns this change's parent added are at the end of each line and named in the line of column names, which is how a reader finds them. The version number is kept for a change an earlier reader would misread. Released firmware and the bridge keep such records.
- **A boiler fault's words are in the status frame whatever the system state** (`sys.t` and `sys.d`), and the web UI's banner goes by them.
- FORK.md says the display sends setpoint 0 (it said "no setpoint"), and names the ways out of an alarm.

Runs on the display and in the browser. No controller code changes and `PROTOCOL_VERSION` does not change. Not breaking. Not an upstream candidate: all of it is the fork's.

Out of scope:

- Stopping a controller's autotune when the alarm is raised during one. The display has no command for it; the autotune's own heat is commanded and counted, and the controller aborts an autotune at its own temperature limit.
- The cases the review lists as inherent in a rule that watches a rise (a boiler boiling with the steam valve open, a spike 10 s before a fault, a link that delivers one report a second unevenly).
- Storage that refuses the write of an acknowledgement, which brings the alarm back at each start.

## Capabilities

### New Capabilities

None.

### Modified Capabilities
- `uncommanded-heat`: jumps of the sensor are taken off the rise; the acknowledgement's count pauses where it restarted; an alarm that cannot be checked can be acknowledged; the storage retry holds at any uptime; the fault's words reach the web UI in every system state.
- `flight-recorder`: the format version stays 1 and columns are added at the end of the line.

## Impact

- `src/display/core/UncommandedHeat.h` (the rule, the alarm, new `StoredAlarm`), `Controller.{h,cpp}` (storage follows `StoredAlarm`; `getSystemFaultTitle()`; the detail in every state), `FlightRecorder.h` (format line), `BoilerTelemetryPlugin.cpp` (`uh.u`), `WebSocketHandler.cpp` (`sys.t`), `BoilerFaultOverlay.{h,cpp}` and `DefaultUI.cpp` (the words for an alarm that cannot be checked).
- `web/src/utils/boilerFault.js`, `BoilerFaultBanner.jsx`, `ApiService.js`, `web/test/boiler-fault.test.js`.
- `test/test_uncommanded_heat`, `test/test_flight_recorder`, `scripts/uncommanded_heat_simtest.py`, `scripts/flight_recorder_simtest.py`, `docs/websocket-api.yaml`, `FORK.md`.
