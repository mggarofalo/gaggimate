## RENAMED Requirements

- FROM: `### Requirement: The steam target is capped at 130 °C for now`
- TO: `### Requirement: The steam target is capped at 145 °C for now`

## MODIFIED Requirements

### Requirement: The steam target is capped at 145 °C for now
The steam target the display uses SHALL be at most 145 °C as displayed, that is before the sensor offset is added. The cap is one constant, `STEAM_TARGET_CAP` in `src/display/core/TemperatureLimits.h`, and is temporary: it stays until the repaired machine has produced data on steam overshoot. A stored steam target above the cap SHALL be limited when it is read and SHALL NOT be rewritten by the display itself: a write of the value already in use leaves the stored value alone.

#### Scenario: Stored target above the cap
- **WHEN** the stored steam target is 155
- **THEN** the steam target in use is 145 °C, and with an offset of 8 the setpoint sent to the controller is 153 °C

#### Scenario: Stored target survives
- **WHEN** the stored steam target is 155 and steam mode is entered or the settings are saved unchanged
- **THEN** the stored steam target is still 155

#### Scenario: Raise at the cap
- **WHEN** the steam target is 145 °C and the user presses the raise button
- **THEN** the steam target stays 145 °C

#### Scenario: Target below the cap
- **WHEN** a client sets the steam target to 125
- **THEN** the steam target is 125 °C
