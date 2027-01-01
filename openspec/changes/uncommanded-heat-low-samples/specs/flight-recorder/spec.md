## MODIFIED Requirements

### Requirement: Each report carries the inputs, the pump, the valve command and the alarm
For each report in the ring the display SHALL also keep, and write as the last five columns: `pump_power` in whole percent; `valve_cmd`, 1 when the display commands the brew valve open; `brew_sw` and `steam_sw`, 1 or 0 as the controller last reported that switch, empty while it has not; and `alarm`: 1 while the uncommanded-heat alarm is up, 2 from an acknowledgement without a check until it is raised again or the display restarts, else 0.

#### Scenario: Steam switch on
- **WHEN** the controller has reported the steam switch pressed and the brew switch not at all
- **THEN** `steam_sw` is 1 and `brew_sw` is empty

#### Scenario: Pump power out of range
- **WHEN** the pump power is not a number, below 0 or above 100
- **THEN** `pump_power` is 0, 0 or 100

#### Scenario: Acknowledged without a check, then found again
- **WHEN** the alarm is acknowledged with no reading of the boiler, and 30 s later the alarm is raised again
- **THEN** the record that is started shows `alarm` 1, then 2 for 30 s, then 1
