## 1. Refactor (behaviour unchanged)

- [x] 1.1 Move the failed-read window, the filter and the use of the latch from `Max31855Thermocouple` into `peripherals/ThermocoupleReadings.h` (no Arduino types) with `test/test_thermocouple_readings/`; the loop still stops reading after a trip; name the suite in `platformio.ini`

## 2. Keep measuring after a trip

- [ ] 2.1 `ThermocoupleReadings` separates a failed sensor (stop reading) from a tripped latch (report it, keep reading); the loop calls the error callback on every cycle in both cases; tests: the temperature follows falling and rising readings after a trip, the latch stays tripped while readings fall, failed reads after a trip still stop the loop

## 3. Measurements

- [ ] 3.1 `OverTemperatureLatch::peakSinceTrip()` with tests in its suite
- [ ] 3.2 `peripherals/BoilerDiagnostics.h`: the sensor's diagnostics, the fault bits and the trip reason, with `test/test_boiler_diagnostics/`; `ThermocoupleReadings` keeps the latest raw sample and fills the diagnostics; `TemperatureSensor::diagnostics()` with an empty default, overridden by the thermocouple
- [ ] 3.3 `peripherals/HeaterTelemetry.h`: `HeaterOutputMeter`, `TrailingOnFraction` and `reportedHeaterPower()`, with `test/test_heater_telemetry/` (measured on-fraction; power 0 when not regulating)
- [ ] 3.4 `Heater` feeds the meter in `writeOutput`, records whether it is regulating, and reports power 0 when it is not

## 4. Protocol and report

- [ ] 4.1 Add `TripReason`, `BoilerDiagnostics` and `SensorData.diagnostics = 18` to `gaggimate.proto`; `PROTOCOL_VERSION` unchanged
- [ ] 4.2 `test/test_sensor_data_compat/` with a copy of stock `v1.10.0`'s protocol definition: both directions of mixing, and the largest sensor frame within 244 bytes; the native environment generates the protocol and builds nanopb
- [ ] 4.3 `GaggiMateController` records the first trip reason and fills the diagnostics in `sendSensorData`

## 5. Checks and bookkeeping

- [ ] 5.1 `pio test -e native`, `pio run -e controller`, `-e display` and `-e display-sim` pass
- [ ] 5.2 List the new paths and edited upstream files in FORK.md
