# autotune-start-check Specification

## Purpose

Defines what the web UI's Calibration tab says about the boiler before a PID autotune is started, and when it treats the boiler temperature as known. Upstream always shows a warning to make sure the boiler is below 50 °C. The fork reads the temperature from the status frames: it confirms a start when the boiler is below the limit and not heating up, warns with the reading when it is too hot or still rising, and keeps upstream's warning when the reading cannot be verified. A test started while the boiler heats finds no reaction and runs at full power until the controller stops it with a thermal fault. The notice never blocks a start. The check and the limit are in `web/src/utils/autotuneStart.js`; `web/src/components/AutotuneStartNotice.jsx` shows the notice.

## Requirements

### Requirement: The autotune start notice uses the measured boiler temperature
Before a PID autotune is started, the Calibration tab of the web UI SHALL show one notice above the autotune inputs, chosen from the boiler temperature the display reports. A known temperature below the limit that is not rising SHALL give a plain confirmation that names the reading, not a warning. A known temperature at or above the limit SHALL give a warning that names the reading and the limit and says to wait until the boiler is below the limit.

#### Scenario: Cold and at rest
- **WHEN** the boiler has read 23.5 °C for the last 30 s
- **THEN** the notice says the boiler is at 23.5°C and that the autotune can start, and no warning is shown

#### Scenario: Too hot
- **WHEN** the boiler reads 93.0 °C
- **THEN** the notice is a warning that says the boiler is at 93.0°C and to wait until it is below 50°C

#### Scenario: Exactly at the limit
- **WHEN** the boiler reads 50.0 °C
- **THEN** the notice is the "too hot" warning

### Requirement: A boiler temperature counts only when it can be verified
The web UI SHALL treat the boiler temperature as known only when its web socket to the display is connected, the newest telemetry frame arrived no more than 3 s ago, and that frame carries the controller's boiler diagnostics (`bd`) with no fault flag set, no trip reason and a raw temperature above 0. When the temperature is not known, the notice SHALL be upstream's warning to make sure the boiler is below the limit.

#### Scenario: Not connected
- **WHEN** the web socket is closed
- **THEN** the notice is upstream's warning

#### Scenario: Controller link down or diagnostics stale
- **WHEN** the newest telemetry frame has no `bd`
- **THEN** the notice is upstream's warning

#### Scenario: Sensor fault
- **WHEN** the newest telemetry frame's `bd` has a fault flag set, or a raw temperature of 0
- **THEN** the notice is upstream's warning

#### Scenario: Controller tripped earlier
- **WHEN** the newest telemetry frame's `bd` has no fault flag but a trip reason, as after an aborted autotune
- **THEN** the notice is upstream's warning

#### Scenario: Frames stop arriving
- **WHEN** the newest telemetry frame arrived more than 3 s ago and the web socket has not closed
- **THEN** within a second or so the notice becomes upstream's warning

#### Scenario: Controller without diagnostics
- **WHEN** the controller runs stock firmware, which sends no diagnostics
- **THEN** the notice is always upstream's warning

### Requirement: A rising boiler temperature is not confirmed
The temperature is rising when the newest reading is more than 1 °C above a reading taken 10 to 20 s before it. A known temperature below the limit that is rising SHALL give a warning that names the reading and says to switch the machine to standby and wait until the temperature stops rising. A temperature at or above the limit SHALL give the "too hot" warning whether or not it is rising.

#### Scenario: Heating up from cold
- **WHEN** the boiler reads 38.0 °C and read 30.0 °C 10 s earlier
- **THEN** the notice is a warning that says the boiler is at 38.0°C and still heating up

#### Scenario: Cooling down
- **WHEN** the boiler reads 45.0 °C and read 46.0 °C 10 s earlier
- **THEN** the notice is the confirmation

#### Scenario: Hot and rising
- **WHEN** the boiler reads 80.0 °C and read 70.0 °C 10 s earlier
- **THEN** the notice is the "too hot" warning

### Requirement: The confirmation needs a verified earlier reading
The confirmation and the "rising" warning SHALL be given only when a telemetry frame that arrived 10 to 20 s before the newest one also carries a verified reading, so that the trend can be told; without one the notice SHALL be upstream's warning. The "too hot" warning does not depend on the trend and SHALL be given without the earlier frame.

#### Scenario: Page just loaded
- **WHEN** the boiler reads 23.5 °C and the first telemetry frame arrived 4 s ago
- **THEN** the notice is upstream's warning, and it becomes the confirmation once 10 s of frames have arrived

#### Scenario: Hot boiler on a page just loaded
- **WHEN** the boiler reads 93.0 °C and the first telemetry frame arrived 1 s ago
- **THEN** the notice is the "too hot" warning

### Requirement: The start limit is one constant
The limit SHALL be `AUTOTUNE_MAX_START_TEMP` in `web/src/utils/autotuneStart.js`, 50 °C as displayed, that is with the sensor offset already subtracted. Every notice that names the limit SHALL take it from that constant.

#### Scenario: Limit in the messages
- **WHEN** the "too hot" warning or upstream's warning is shown
- **THEN** it names 50°C, from the constant

### Requirement: The start notice does not block a start
The Start Autotune button SHALL be enabled and disabled exactly as upstream enables and disables it, whatever the notice says.

#### Scenario: Start while too hot
- **WHEN** the notice is the "too hot" warning and the autotune inputs are valid
- **THEN** the Start Autotune button is enabled
