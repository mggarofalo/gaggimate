## Why

A second independent review of the uncommanded-heat work (PR #31, before it merged) found that the fix for sensor steps hides real heating behind samples that read low.

- **A (should fix).** The jump term compares each second's lowest sample with that of the second before. After one sample that reads low, the next second's rise is the recovery, and all of it above 2 °C is taken off the rise the rule weighs. Replayed on flight record 10 with one sample in every 5 s reading 2.8 °C low, the event of 2027-01-01 is not found at all; the rule before the step fix found it in every such case. The machine's own records hold such samples: 2 in 323 s of standby (3.0 °C), 14 in 451 s while the thermocouple was handled (up to 7.8 °C).
- **B.** The count of seconds at rest is kept from before the alarm is raised. After a silence of just under 90 s an alarm raised by the short lag can be acknowledged at once, for 12 s, and is then raised again.
- **C.** The count survives a silence of 87 to 90 s whatever the boiler did in it: the readings from before the silence have left the 45 to 90 s reference before the first judged second, and "a silence that empties the history" only starts at 90 s.
- **G.** Between the two taps of an acknowledgement the panel no longer says that the boiler cannot be checked, and neither the log nor the flight record says whether an acknowledgement was checked.

The reviewer offered a two-line fix for A: move the level a jump is measured from only when the reading is at or above it. Tested here, it brings the first review's finding back under the sensor's own flicker: with each sample one step of the converter (0.25 °C) above or below its level, two sensor steps raise the alarm in 379 of 1,920 runs, because a level that only moves up is rarely reached again exactly, so the allowance of 2 °C a second grows for as long as it is not, and the steps earn no credit.

## What Changes

- **A reading below the level it has reached is not a new level.** Jumps are measured from the highest level the reading has reached since the lag. A second counts as at that level when its lowest sample is within 1.0 °C of it (the sensor's own wobble), and only such a second restarts the allowance of 2 °C a second. A second that reads lower is treated as a second without a reading: a heater could have gone on heating behind it. The level the walk starts from is the highest of three seconds, so one low sample at the lag is not a level either.
- **Raising the alarm sets the count of seconds at rest to 0.**
- **Ninety seconds without a judged second set it to 0**, which is when no reading from before is left in the reference. This replaces "a silence that empties the history".
- **The panel keeps saying that the boiler cannot be checked between the two taps.**
- **An acknowledgement without a check is logged as one, and marked in the flight record**: the `alarm` column reads 2 from such an acknowledgement until the alarm is raised again or the display restarts.

Runs on the display. No controller code changes and `PROTOCOL_VERSION` does not change. Not breaking. Not an upstream candidate.

Documented, not changed (the review's notes D, E and F):

- A link that never delivers three seconds of readings in a row leaves an alarm that neither the count nor the blind acknowledgement can clear: the count never has a judged second, and readings do arrive. The same link finds no fault either. Nothing known produces it; FORK.md's last way out covers it.
- Steps that take two seconds to arrive, and four or more steps, are still a finding. The term removes what one second rises beyond 2 °C, which is how a raw sample steps.
- After a shot the term is large in normal use (10.25 °C in the three-shots record, where the reading recovers by up to 14 °C in a second), so a fault that starts within 45 s of a shot can be found up to 45 s later. The heater is commanded on then, which delays a finding more.

## Capabilities

### New Capabilities

None.

### Modified Capabilities
- `uncommanded-heat`: what a jump is measured from; when the count of seconds at rest starts again; the panel's words between the taps; an unchecked acknowledgement is logged and recorded.
- `flight-recorder`: the `alarm` column's third value.

## Impact

- `src/display/core/UncommandedHeat.h` (the jump term, the count, `Ack::ClearedUnchecked`, the alarm's recorded state), `BoilerReport.h` and `FlightRecorder.h` (the `alarm` column), `Controller.cpp` (the log line), `BoilerTelemetryPlugin.cpp`, `BoilerFaultOverlay.cpp`.
- `test/test_uncommanded_heat` (the reviewer's table of low samples on flight record 10, steps with flicker), `test/test_flight_recorder`, `scripts/uncommanded_heat_simtest.py`, `FORK.md`.
