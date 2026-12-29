## 1. Refactor (behaviour unchanged)

- [x] 1.1 `temperature_limits::clampSteamTarget` with `STEAM_TARGET_CAP` equal to `MAX_TEMP`; the steam getter and setter in `Settings` and the steam raise and lower handlers in `Controller` go through it; tests in `test/test_temperature_limits/` still pass

## 2. Steam cap

- [x] 2.1 `STEAM_TARGET_CAP` is 130; the setter leaves the stored value alone when the value in use would not change (`steamTargetToStore`); tests for the cap, the setpoint with an offset, and the stored value surviving

## 3. Diagnostics reach the display

- [x] 3.1 `GaggiMateClient::onBoilerDiagnostics`, called after the sensor callback for every sensor report
- [x] 3.2 `src/display/core/BoilerReport.h`: the report, the diagnostics and their freshness rule, tested in `test/test_flight_recorder/`

## 4. Flight recorder

- [x] 4.1 `src/display/core/FlightRecorder.h`: ring, recorder state, line and header format, draining into a sink within the size bounds, which records to delete, the trigger; `test/test_flight_recorder/` covers each and is named in `platformio.ini`
- [x] 4.2 `BoilerTelemetryPlugin`: builds a report per sensor report, marks the trip on error 4, writes on its own task to LittleFS, adds `bd` to the fast status frame, serves `/api/flight-records`; registered in `Controller`

## 5. Simulator

- [x] 5.1 The mock client sends diagnostics and raises an error on the console commands `controller diagnostics on|off` and `controller error N`; `sim/README.md`
- [x] 5.2 `scripts/flight_recorder_simtest.py`: the `/ws` keys with and without diagnostics, the steam cap in the reported setpoint, a record after error 4, fetching it with and without pairing

## 6. Checks and bookkeeping

- [x] 6.1 `FORK.md`: the new paths and edited upstream files
- [x] 6.2 `pio test -e native`, `pio run -e display`, `-e display-headless`, `-e display-sim`, `-e controller`; `openspec validate display-recorder --strict`
