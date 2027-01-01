## RENAMED Requirements

- FROM: `### Requirement: A rising boiler temperature is not confirmed`
- TO: `### Requirement: A heating boiler is not confirmed`

## MODIFIED Requirements

### Requirement: The autotune start notice uses the measured boiler temperature
Before a PID autotune is started, the Calibration tab of the web UI SHALL show one notice above the autotune inputs, chosen from the boiler temperature and the verdict the display reports. For a boiler that is not heating, a known temperature below the limit SHALL give a plain confirmation that names the reading, and one at or above the limit SHALL give a warning that names the reading and the limit and says to wait.

#### Scenario: Cold and at rest
- **WHEN** the boiler has read 23.5 °C for the last 30 s with the heater off
- **THEN** the notice says the boiler is at 23.5°C and that the autotune can start, and no warning is shown

#### Scenario: Too hot
- **WHEN** the boiler reads 93.0 °C and is not heating
- **THEN** the notice is a warning that says the boiler is at 93.0°C and to wait until it is below 50°C

#### Scenario: Exactly at the limit
- **WHEN** the boiler reads 50.0 °C and is not heating
- **THEN** the notice is the "too hot" warning

### Requirement: A boiler temperature counts only when it can be verified
The web UI SHALL treat the boiler temperature as known only when its web socket to the display is connected, the newest telemetry frame arrived no more than 3 s ago, and that frame carries the display's verdict (`ats`) with a value other than `unknown`. When the temperature is not known, the notice SHALL be upstream's warning to make sure the boiler is below the limit.

#### Scenario: Not connected
- **WHEN** the web socket is closed
- **THEN** the notice is upstream's warning

#### Scenario: Controller link down or diagnostics stale
- **WHEN** the display has had no sensor report with diagnostics for more than 3 s
- **THEN** the display's verdict is `unknown` and the notice is upstream's warning

#### Scenario: Sensor fault
- **WHEN** the sensor reports carry a fault flag, or a raw temperature of 0
- **THEN** after 3 s of them the display's verdict is `unknown` and the notice is upstream's warning

#### Scenario: Controller tripped earlier
- **WHEN** the sensor reports carry no fault flag but a trip reason, as after an aborted autotune
- **THEN** after 3 s of them the display's verdict is `unknown` and the notice is upstream's warning

#### Scenario: Frames stop arriving
- **WHEN** the newest telemetry frame arrived more than 3 s ago and the web socket has not closed
- **THEN** within a second or so the notice becomes upstream's warning

#### Scenario: Controller without diagnostics
- **WHEN** the controller runs stock firmware, which sends no diagnostics
- **THEN** the display's verdict is always `unknown` and the notice is always upstream's warning

#### Scenario: Display without a verdict
- **WHEN** the telemetry frames carry no `ats`, as from a display that runs older firmware
- **THEN** the notice is upstream's warning

### Requirement: A heating boiler is not confirmed
The display SHALL take the boiler as heating when a verified sensor report from the last 30 s says the heater was on, or when the newest verified reading is more than 1 °C above a verified reading taken 10 to 20 s before it. A heating boiler SHALL give a warning, at any temperature, that names the reading and says that an autotune cannot start and to switch the machine to standby and wait.

#### Scenario: Heating up from cold
- **WHEN** the machine is in brew mode and the boiler reads 38.0 °C on its way to 93 °C
- **THEN** the notice is a warning that says the boiler is at 38.0°C and heating

#### Scenario: Heater just switched off
- **WHEN** the heater was on 10 s ago and the reading has not moved since
- **THEN** the display's verdict is `heating`

#### Scenario: Holding brew temperature
- **WHEN** the boiler has read 93.0 °C for a minute and the heater comes on now and then to hold it
- **THEN** the notice is the "heating" warning, not the "too hot" warning

#### Scenario: Heat still arriving
- **WHEN** the heater has been off for 30 s and the boiler reads 38.0 °C, having read 36.0 °C 10 s earlier
- **THEN** the display's verdict is `heating`

#### Scenario: Cooling down
- **WHEN** the heater has been off for 30 s and the boiler reads 45.0 °C, having read 46.0 °C 10 s earlier
- **THEN** the notice is the confirmation

#### Scenario: Hot and rising
- **WHEN** the boiler reads 80.0 °C and read 70.0 °C 10 s earlier
- **THEN** the notice is the "heating" warning

### Requirement: The confirmation needs a verified earlier reading
While the heater is off, the display SHALL give the verdict `steady` only when a verified sensor report taken 10 to 20 s before the newest one exists, so that the trend can be told; without one the verdict SHALL be `unknown`. The display keeps this history itself, so the notice does not depend on how long the page has been open.

#### Scenario: Display just started
- **WHEN** the boiler reads 23.5 °C with the heater off and the display's first verified sensor report arrived 4 s ago
- **THEN** the display's verdict is `unknown` and the notice is upstream's warning, and it becomes the confirmation once 10 s of reports have arrived

#### Scenario: Page just loaded
- **WHEN** the page is loaded while the display has had verified reports of a cold boiler at rest for a minute
- **THEN** the notice is the confirmation as soon as the first telemetry frame arrives

#### Scenario: Hot boiler on a page just loaded
- **WHEN** the page is loaded while the display has had verified reports of a boiler at 93.0 °C that is not heating for a minute
- **THEN** the notice is the "too hot" warning as soon as the first telemetry frame arrives

#### Scenario: Heater on in a display that just started
- **WHEN** the display's first verified sensor report arrived 2 s ago and says the heater is on
- **THEN** the display's verdict is `heating`

## ADDED Requirements

### Requirement: The display refuses an autotune start while the boiler is heating
When a request to start a PID autotune arrives and the display's verdict is `heating`, the display SHALL NOT start the test: it SHALL send nothing to the controller and SHALL leave the mode as it is. With the verdict `steady` or `unknown` it SHALL start the test as upstream does. The boiler's temperature alone SHALL NOT refuse a start.

#### Scenario: Start while heating
- **WHEN** the machine is in brew mode, the heater is on, and a client sends `req:autotune-start`
- **THEN** no test starts and the machine stays in brew mode

#### Scenario: Start when the display cannot tell
- **WHEN** the display's verdict is `unknown` and a client sends `req:autotune-start`
- **THEN** the test starts

#### Scenario: Start while too hot
- **WHEN** the boiler reads 93.0 °C, the verdict is `steady`, and a client sends `req:autotune-start`
- **THEN** the test starts

### Requirement: Every autotune start request is answered
The display SHALL answer `req:autotune-start` with `res:autotune-start`, carrying the request's `rid`, `success`, and when `success` is false a `reason`: `heating` when it refused because the boiler is heating, `busy` when a process is active or the machine is not ready, which upstream drops without a word.

#### Scenario: Refused for heating
- **WHEN** a start arrives while the display's verdict is `heating`
- **THEN** the display answers `success` false with `reason` `heating`

#### Scenario: Refused as busy
- **WHEN** a start arrives while a brew is running
- **THEN** the display answers `success` false with `reason` `busy`

#### Scenario: Started
- **WHEN** the display starts the test
- **THEN** it answers `success` true

### Requirement: The web UI says why a start was not made
When the answer to a start has `success` false, the web UI SHALL stop showing the test as in progress and SHALL show, above the autotune inputs, a warning that says the test was not started and why. It SHALL NOT show the "Autotune Failed" card. Without an answer the web UI SHALL behave as upstream.

#### Scenario: Refused for heating
- **WHEN** the display answers a start with `success` false and `reason` `heating`
- **THEN** the page shows the autotune inputs again with a warning that the test was not started because the boiler is heating

#### Scenario: Refused as busy
- **WHEN** the display answers a start with `success` false and `reason` `busy`
- **THEN** the page shows the autotune inputs again with a warning that the test was not started because the machine is busy or not ready

#### Scenario: Started
- **WHEN** the display answers `success` true
- **THEN** the page shows the test in progress until its result or its failure arrives

#### Scenario: No answer
- **WHEN** no `res:autotune-start` arrives
- **THEN** the page shows the test in progress, as upstream

### Requirement: The display's verdict needs a verified sensor report
The display SHALL give the verdict `unknown` unless a sensor report from the last 3 s is verified: it carries the controller's diagnostics with no fault flag set, no trip reason and a raw temperature above 0. Reports that are not verified SHALL be left out of the display's history and SHALL NOT clear it.

#### Scenario: No verified report for 3 s
- **WHEN** the newest verified sensor report is more than 3 s old
- **THEN** the verdict is `unknown`

#### Scenario: One report without diagnostics
- **WHEN** one sensor report without diagnostics arrives between verified reports of a cold boiler at rest
- **THEN** the verdict stays `steady`

### Requirement: The heating rule has one definition
The rule for heating SHALL be defined in `src/display/core/AutotuneStart.h` and nowhere else. The display SHALL publish its verdict, `heating`, `steady` or `unknown`, as `ats` in the fast status frame, and the web UI SHALL show that verdict and SHALL NOT compute one of its own.

#### Scenario: Verdict in the status frame
- **WHEN** the boiler is heating
- **THEN** each fast status frame carries `ats` with the value `heating`
