## Why

The temporary steam cap of 130 °C is probably too low to steam with. Upstream's default steam target is 145 °C (`targetSteamTemp` in `Settings.h`), which is 10 °C under the 155 °C target the boiler overshot on 2026-12-27; the owner considers that value fine.

## What Changes

- **Steam cap raised to 145 °C.** `STEAM_TARGET_CAP` in `src/display/core/TemperatureLimits.h` goes from 130 to 145, as displayed (before the offset is added). With this machine's offset of 8 the highest setpoint sent to the controller is 153 °C instead of 138 °C. The cap stays temporary, and a stored setting above it is still limited when read and not rewritten.

Runs on the display only. `PROTOCOL_VERSION` does not change and the controller is not touched. Not a breaking change.

Out of scope:

- Removing the cap or making it a setting.
- Any change to when the controller trips, to steam control or to the PID.
- The format examples in `flight-recorder` and the offset example in `boiler-telemetry`, which use a target of 130 °C that is still allowed.

Upstream candidate: no. The cap is the fork's and temporary.

## Capabilities

### New Capabilities

None.

### Modified Capabilities
- `boiler-temperature-limits`: the temporary steam cap is 145 °C instead of 130 °C.

## Impact

- Edited: `src/display/core/TemperatureLimits.h` (the constant and its comment), `test/test_temperature_limits/`, `scripts/flight_recorder_simtest.py` (`STEAM_CAP`), `FORK.md` (the value).
- No new paths and no newly edited upstream files.
- A new display build has to be flashed or installed through the update flow.
