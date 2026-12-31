## Why

An independent audit of the fork's controller changes (`v1.10.0-fork5..35771e46`) found four places where the controller's behaviour around a thermal trip is weaker than it should be. None was seen to fail on the machine; each is a hole in a rule.

- The controller applies any boiler setpoint it is sent. The display limits what it sends to 160 °C, so a setpoint of 500, infinity or NaN needs a display bug or other display firmware, but then the heater runs at full power until the 170 °C latch, and NaN reaches a float-to-unsigned cast that is undefined behaviour.
- The over-temperature latch trips when a sample is filtered, and the shutdown runs at the start of the next 250 ms cycle.
- The temperature filter starts at 0, so for about 5 s after a controller restart the filtered temperature is far below the boiler's. A boiler already above 170 °C trips 13 samples late, and a setpoint that arrives in that window is regulated against a boiler that looks cold.
- The first sensor report after a trip can carry fault value 4 with trip reason 0 (seen on the bench, 2026-12-31): the latch is set on the thermocouple's task before the shutdown records the reason.

## What Changes

- **The controller limits every boiler setpoint it receives.** A setpoint that is not a finite number, or is negative, is treated as 0 (heater off). A setpoint above `MAX_BOILER_SETPOINT` is treated as that constant. The constant is 160 °C, as the thermocouple reads it: the most today's display can send, so nothing the owner can do now changes. The value was chosen by the orchestrating agent as pure defence; the owner has not chosen one.
- **The shutdown runs in the cycle of the sample that trips the latch**, and likewise in the cycle of the read that fails the sensor, instead of one cycle later.
- **The temperature filter starts from the first good sample**, as the dual boiler's thermistors already do.
- **Fault value 4 and the trip reason agree in every report**: a report with the over-temperature bit has a trip reason, and a report with trip reason 1 has the bit.

Runs on the controller only. `PROTOCOL_VERSION` stays 16 and the wire format is unchanged. Not a breaking change.

Nothing here makes the heater turn on, or stay on, where it is off today. The setpoint limit only lowers setpoints. The filter change makes the first samples after a restart read higher, which trips sooner and heats less.

Tested without the machine: native suites `test_setpoint_limit`, `test_thermocouple_readings` and `test_boiler_diagnostics`, and `pio run -e controller`. The image is then flashed to the bench controller (on USB, machine unpowered) before it goes into the machine.

The same branch carries bug fixes that change no requirement and so are not specified here: the controller's send pump moves to its own task (audit B1), the error state becomes atomic (A3), outputs are held off on every loop while a thermal fault is latched, the ping watchdog survives the `millis()` wrap, and the log lines after a trip say what happened at most once every 30 s.

Out of scope:

- Anything in `src/display`. The display's half of the setpoint finding (the steam cap applies before the offset) belongs to another change.
- The dual boiler's thermistors, beyond what they share with the single boiler.
- A rule that trips when the heater runs and the temperature does not rise.
- The value of `MAX_SAFE_TEMP`.

Upstream candidate: the setpoint limit and the filter seed would apply upstream as they are, in `onBoilerControl` and in upstream's thermocouple loop. The rest depends on the fork's files.

## Capabilities

### New Capabilities

None.

### Modified Capabilities
- `boiler-temperature-limits`: the controller limits the setpoints it receives; it no longer trusts the display.
- `boiler-telemetry`: when the shutdown runs, where the filter starts, and the agreement of the over-temperature fault bit and the trip reason.

## Impact

- New: `lib/GaggiMateController/src/peripherals/SetpointLimit.h`, `test/test_setpoint_limit/`.
- Edited, the fork's own: `ThermocoupleReadings.h`, `BoilerDiagnostics.h`, `test/test_thermocouple_readings/`, `test/test_boiler_diagnostics/`.
- Edited, upstream's: `lib/GaggiMateController/src/GaggiMateController.cpp` (`onBoilerControl`, `sendSensorData`, the `S` summary), `Max31855Thermocouple.cpp` (the loop), `platformio.ini` (the list of native suites).
- A new controller build has to be flashed. The display needs nothing.
