## Context

Single-boiler controller, as in the owner's machine. The thermocouple task reads every 250 ms, `ThermocoupleReadings::accept` filters the sample and feeds `OverTemperatureLatch`, and the task's error callback is `GaggiMateController::thermalRunawayShutdown`. The display's commands arrive on the endpoint's dispatch task; the main loop sends a sensor report every 250 ms.

## Decisions

**The setpoint limit is one pure function, applied where setpoints arrive.** `acceptedBoilerSetpoint()` in a new header `SetpointLimit.h` holds the rule and the constant; `onBoilerControl` passes the received value through it before anything else uses it. That callback is the only place a setpoint other than 0 enters the controller (the dual boiler's `steamRequestedSetpoint` is filled there too), so one call covers both heaters and every display version. Putting it in `Heater::setSetpoint` was the alternative; it would also work, but it edits a second upstream file and hides a rule about what the controller accepts inside the heater.

**Infinity is 0, not the maximum.** A setpoint that is not a finite number is not a request for a high temperature; it is a broken sender. Off is the safe reading. A finite setpoint above the constant is a plausible request and is limited to it.

**160.0 °C, as the thermocouple reads it.** The display sends target plus offset limited to 160, so 160 is the highest setpoint an unmodified display produces. The constant is the orchestrating agent's choice, stated as such in the code comment; the owner may lower it in that one place.

**No log line when a setpoint is limited.** The display repeats its setpoint, so a line per received setpoint would flood the log. The setpoint the controller holds is already in every sensor report (`diagnostics.setpoint`) and in the `S` summary.

**One cycle of the thermocouple loop becomes a function that can be tested.** `runThermocoupleCycle()` in `ThermocoupleReadings.h` takes the readings and three callables (read a sample, publish the temperature, report a fault). It is introduced with the order the loop has today (report, then read), with a test, and the behaviour change then swaps the order: read and filter first unless the sensor has failed, then report if the sensor has failed or the latch has tripped. The fault is still reported on every cycle while it holds, as the spec already requires.

**The filter seeds itself.** `ThermocoupleReadings` records whether it has filtered a sample; the first good sample becomes the filtered temperature. Before any good sample the filtered temperature is still 0 and the sensor is still in its error state, so the heater stays off until the first good read, as now. A single first sample above 170 °C now trips at once, where before a lone sample needed to be above 850 °C to do so. That is the intent: after a restart the first sample is the only evidence there is. The MAX31855 driver returns a status for a failed read, which the loop turns into a sample of 0, so a failed first read cannot seed the filter.

**Agreement comes from what is read first, plus one derived value.** `sendSensorData` reads the recorded trip reason before it takes the sensor's diagnostics. The latch never clears, so a recorded reason of 1 implies the later snapshot has the bit. For the other direction `reportedTripReason()` in `BoilerDiagnostics.h` reports 1 when the snapshot has the over-temperature bit and no reason has been recorded yet; the shutdown that follows records 1 for that case, or an earlier reason wins and is reported from then on. `TripRecord` becomes atomic with a compare-exchange, so two tasks cannot both be first.

## Upstream files edited

- `lib/GaggiMateController/src/GaggiMateController.cpp`: `onBoilerControl` is there (one line), and `sendSensorData` and the `S` summary build the report.
- `lib/GaggiMateController/src/peripherals/Max31855Thermocouple.cpp`: the loop, already delegating to the fork's header.
- `platformio.ini`: the comment naming the native suites.

## Risks

- **A spurious first sample trips the controller at start.** Accepted, see above; the trip is cleared by a restart.
- **A report between the latch and the shutdown shows trip reason 1 while the error code sent to the display is still on its way.** That is true of the fault bit today; the report is now consistent with itself.
- **Rebase.** Three small edits in `GaggiMateController.cpp` and the loop in `Max31855Thermocouple.cpp`, all in lines the fork has changed before.
