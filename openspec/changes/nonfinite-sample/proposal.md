## Why

`ThermocoupleReadings::accept` decides that a read failed with `sample <= 0.0f`. A sample that is NaN passes that test, because no comparison with NaN is true. It then goes into the filter, and the filtered temperature is NaN from then on: every later good sample is mixed with NaN and stays NaN. A NaN temperature never trips the over-temperature latch, is not counted as a failed read, and does not put the sensor in its error state (`filtered <= 0` is false too), so the heater goes on regulating on a temperature that is not a number.

Positive infinity passes the test as well. It makes the filter infinite for good, which trips the over-temperature latch on that sample: the heater goes off, but the published temperature and the peak are infinite from then on.

The MAX31855 driver in use cannot produce such a sample today (it scales a 14-bit integer), so this closes a hole in the rule, not a fault seen on the machine.

## What Changes

- **A sample that is not a finite number is a failed read.** NaN, positive infinity and negative infinity are treated as a sample of zero or below: the read counts in the 20-read error window, `raw_temperature` is 0, and the filter is not touched. Ten such reads in the window put the sensor in its error state, which turns the heater off through the sensor-fault path, as ten zero reads do.
- **Positive infinity still trips the over-temperature latch**, on the sample that carries it, as it does today. Making it only a failed read would leave the heater regulating on the last good temperature for up to ten reads (about 2.5 s at one read every 250 ms), or for as long as fewer than half the reads are infinite, in a case where today it goes off at once. What changes for positive infinity is that the filtered temperature and the peak stay finite: the latch trips without recording a temperature (`OverTemperatureLatch::trip`), and the peak follows the finite readings after it.

Runs on the controller only. `PROTOCOL_VERSION` does not change. Not a breaking change. Nothing here makes the heater turn on, or stay on, where it is off today: NaN and negative infinity never turned it off before and now can, and positive infinity trips as before.

Tested without the machine: `pio test -e native -f test_thermocouple_readings` covers the rule, and `pio run -e controller` builds the image. It goes into the controller build that is flashed on the bench.

Out of scope:

- The log line in `Max31855Thermocouple.cpp` ("below 0°C"), which stays as upstream has it.
- `NtcThermistor`, which already rejects a temperature that is not finite.
- Any change to the trip threshold or the error window.

Upstream candidate: no as it stands, because `ThermocoupleReadings.h` is the fork's file. The same one-line test would apply to upstream's loop in `Max31855Thermocouple.cpp`.

## Capabilities

### New Capabilities

None.

### Modified Capabilities
- `boiler-telemetry`: a thermocouple sample that is not a finite number is a failed read.

## Impact

- Edited: `lib/GaggiMateController/src/peripherals/ThermocoupleReadings.h` (the failed-read test and its comment), `OverTemperatureLatch.h` (`trip()`), `test/test_thermocouple_readings/`, `test/test_over_temperature_latch/`. All four are the fork's own.
- No new paths and no newly edited upstream files.
- A new controller build has to be flashed.
