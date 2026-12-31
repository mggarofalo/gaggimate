## 1. Refactoring (behaviour unchanged)

- [x] 1.1 The body of the `comms.onError` lambda in `src/display/core/Controller.cpp` becomes `Controller::onControllerError(int)`

## 2. A sync is checked

- [x] 2.1 `Sink::sync()` returns the bytes storage holds; `Writer` ends the record when that is not what it wrote and remembers that the record lost data; `test/test_flight_recorder/` covers a sync that stores less, a write that is dropped without an error, and a record that ends at its size limit
- [x] 2.2 `BoilerTelemetryPlugin::sync()` returns `File::size()` after the flush; `end()` logs an incomplete record with both figures

## 3. A trip without history writes no record

- [x] 3.1 `boiler_report::showsTrip`; `Recorder::trip()` refuses when no report in the ring precedes the trip; the suite covers an empty ring, a ring of tripped reports, one earlier report, and reports without diagnostics
- [x] 3.2 `BoilerTelemetryPlugin::onError` logs why no record was started

## 4. A report that shows a trip is the thermal error

- [x] 4.1 `BoilerTelemetryPlugin::onReport` calls `Controller::onControllerError(ERROR_CODE_RUNAWAY)` for a report that shows a trip; the suite covers the predicate
- [x] 4.2 The simulator's mock controller can trip without sending the error (`controller trip`); `scripts/flight_recorder_simtest.py` checks that the display then shows error 4 and writes a record

## 5. Stack readout (no requirement)

- [x] 5.1 `StackMonitorPlugin` logs the least free stack of `nimble_host`, `GmDispatch` and `FlightRecorder` once a minute

## 6. Checks and bookkeeping

- [x] 6.1 FORK.md lists the new files and the edited upstream files
- [x] 6.2 The checks in FORK.md under "CI"; `openspec validate display-hardening --strict`
