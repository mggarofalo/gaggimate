## 1. Setpoint limit

- [ ] 1.1 `SetpointLimit.h` holds `MAX_BOILER_SETPOINT` and `acceptedBoilerSetpoint()`; `test/test_setpoint_limit/` covers in range, at and above the constant, NaN, both infinities, negative and zero
- [ ] 1.2 `onBoilerControl` passes the received setpoint through it before any use

## 2. Thermocouple cycle

- [ ] 2.1 Refactor: `runThermocoupleCycle()` in `ThermocoupleReadings.h` holds one cycle in today's order (report, then read); `Max31855Thermocouple::loop` calls it; `test/test_thermocouple_readings/` covers the order
- [ ] 2.2 The cycle reads first and reports after, so a trip or a sensor failure is reported in the cycle that causes it; the suite covers the four scenarios
- [ ] 2.3 The filter starts from the first good sample; the suite covers first and second sample, a hot first sample and failed reads before the first good one

## 3. Fault bits and trip reason agree

- [ ] 3.1 `reportedTripReason()` in `BoilerDiagnostics.h`; `TripRecord` is atomic; `test/test_boiler_diagnostics/` covers both
- [ ] 3.2 `sendSensorData` and the `S` summary read the recorded reason before the sensor's diagnostics and report through `reportedTripReason()`

## 4. Checks and bookkeeping

- [ ] 4.1 FORK.md lists `SetpointLimit.h`, `test/test_setpoint_limit/` and the edits; `platformio.ini` names the new suite
- [ ] 4.2 `pio test -e native -i "test_ota_*"`, `pio run -e controller`; `openspec validate gm-controller-hardening --strict`
- [ ] 4.3 After archiving, the Purpose of `boiler-temperature-limits` no longer says the controller trusts what it is sent
