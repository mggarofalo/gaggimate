## 1. Refactoring (behaviour unchanged)

- [x] 1.1 `flight_recorder::Recorder::trip` takes the error that starts the record and keeps it for the header; `BoilerTelemetryPlugin::onError` becomes `startRecord(error)`. Error 4 is still the only one that starts a record; `test_flight_recorder` unchanged and green
- [x] 1.2 The words for an error come from one pure function: new `src/display/core/BoilerFault.h` with `describe`, `Controller::getBoilerFault()`, and `getSystemStateMessage()` asks it. The words are unchanged

## 2. The rule and the alarm (pure, not yet used)

- [x] 2.1 `uncommanded_heat::Detector` and `Monitor` in `src/display/core/UncommandedHeat.h`; `UncommandedHeatStore` for NVS
- [x] 2.2 `test/test_uncommanded_heat/` with the machine's records under `data/`: flight record 10 and the same event at 1 Hz (found, and when), seven episodes of normal use and the nearest miss (not found, with their margins), synthetic boilers for what was never recorded (standby, part power, a brew hold, a sensor step, full power and its coast, report rates), what is unknown, the uptime wrap, and the alarm (raised once, restored, acknowledged only at rest, raised again)

## 3. The flight record

- [x] 3.1 `boiler_report::Report` gains pump power, the two switch inputs, the valve command and the alarm; format v2 with five more columns and a header that says which figures are commands; a record of any version is a record; `test_flight_recorder` and `scripts/flight_recorder_simtest.py` follow

## 4. The display acts on it

- [x] 4.1 `Controller` keeps the switch inputs and the valve command, owns the monitor, restores and stores the alarm, sends no setpoint and stays in standby while it is up, and acknowledges it; its error state, error code and messages include it
- [x] 4.2 `BoilerTelemetryPlugin` fills the new report fields, feeds the monitor, starts a record with error 100 when the alarm is raised, publishes `io` and `uh`, and answers `req:boiler-fault:ack`; `WebSocketHandler` publishes the code and the detail in `sys`
- [x] 4.3 The words: `BoilerFault.h` has the alarm's text and the trip's by reason; nothing says "restart..." any more
- [x] 4.4 `BoilerFaultOverlay` shows a fault on the touch screen, with the Acknowledge button for the alarm; `DefaultUI` drives it and keeps the screen bright

## 5. The simulator

- [x] 5.1 Console commands `controller heat on|off` and `controller brew-switch|steam-switch on|off`; the mock's on-fraction is what a controller would command and its boiler heats no faster than a real one; `scripts/uncommanded_heat_simtest.py`

## 6. The web UI

- [x] 6.1 `ApiService` keeps `sys.d`, `uh` and `io`; `boilerFault.js` and `BoilerFaultBanner.jsx`, mounted on every page; `web/test/boiler-fault.test.js`
- [x] 6.2 The tile "Heater Power" becomes "Heater Command" in all eight catalogues

## 7. Checks and bookkeeping

- [x] 7.1 `FORK.md`, the suite's line in `platformio.ini`, `docs/websocket-api.yaml`
- [x] 7.2 Every native suite, the web lint and tests, `pio run -e display`, `-e display-headless`, `-e controller` and `-e display-sim`, `scripts/check_pins.py`; `openspec validate uncommanded-heat --strict`
- [x] 7.3 Against the simulator: `scripts/uncommanded_heat_simtest.py` and `scripts/flight_recorder_simtest.py`, screenshots of the panel, and the banner in a browser
- [x] 7.4 The whole 1 Hz history of the machine (2026-12-31 17:43 to 2027-01-01 07:00) replayed through the compiled header: findings only in the event
