## Why

`ThermocoupleReadings::accept` decides that a read failed with `sample <= 0.0f`. A sample that is NaN passes that test, because no comparison with NaN is true. It then goes into the filter, and the filtered temperature is NaN from then on: every later good sample is mixed with NaN and stays NaN. A NaN temperature never trips the over-temperature latch, is not counted as a failed read, and does not put the sensor in its error state (`filtered <= 0` is false too), so the heater goes on regulating on a temperature that is not a number. Positive infinity passes the test as well and makes the filter infinite for good.

The MAX31855 driver in use cannot produce such a sample today (it scales a 14-bit integer), so this closes a hole in the rule, not a fault seen on the machine.

## What Changes

- **A sample that is not a finite number is a failed read.** NaN, positive infinity and negative infinity are treated exactly as a sample of zero or below: the read counts in the 20-read error window, `raw_temperature` is 0, and the filter and the over-temperature latch are not touched. Ten such reads in the window put the sensor in its error state, which turns the heater off through the sensor-fault path, as ten zero reads do.
- Positive infinity is a failed read, not an over-temperature trip. An infinite sample is a broken measurement, not a hot boiler; a single one would otherwise latch the controller off until power-off and record an infinite peak. A sensor that keeps sending them is shut off by the error window within ten reads (about 2.5 s at one read every 250 ms), the same delay a dead thermocouple has today.

Runs on the controller only. `PROTOCOL_VERSION` does not change. Not a breaking change. Nothing here makes the heater turn on where it stays off today: the change only adds samples to the set that count as failed.

Tested without the machine: `pio test -e native -f test_thermocouple_readings` covers the rule, and `pio run -e controller` builds the image. It goes into the controller build that is flashed on the bench.

Out of scope:

- The log line in `Max31855Thermocouple.cpp` ("below 0°C"), which stays as upstream has it.
- `NtcThermistor`, which already rejects a temperature that is not finite.
- Any change to the trip threshold, the error window or the latch.

Upstream candidate: no as it stands, because `ThermocoupleReadings.h` is the fork's file. The same one-line test would apply to upstream's loop in `Max31855Thermocouple.cpp`.

## Capabilities

### New Capabilities

None.

### Modified Capabilities
- `boiler-telemetry`: a thermocouple sample that is not a finite number is a failed read.

## Impact

- Edited: `lib/GaggiMateController/src/peripherals/ThermocoupleReadings.h` (the failed-read test and its comment), `test/test_thermocouple_readings/`.
- No new paths and no newly edited upstream files.
- A new controller build has to be flashed.
