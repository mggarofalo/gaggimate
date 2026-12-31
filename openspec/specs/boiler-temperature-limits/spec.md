# boiler-temperature-limits Specification

## Purpose

Defines the range of boiler temperatures the display may ask the controller for. Upstream bounded only the touch screen's up and down buttons; the fork bounds every source of a target. The range is in `src/display/core/TemperatureLimits.h` (limits in `constants.h`). The controller does not trust what it is sent: it limits every setpoint it receives with its own rule, in `lib/GaggiMateController/src/peripherals/SetpointLimit.h`, and shuts down at 170 °C whatever the setpoint.

## Requirements

### Requirement: Every boiler target is within 0 to 160 °C
A boiler target from any source (settings, the selected profile, a running brew, the web API, HomeKit, the touch screen) SHALL be limited to 0–160 °C before it is used. A target that is not a finite number SHALL be treated as 0, which means heater off.

#### Scenario: Profile above the range
- **WHEN** the selected profile's temperature is 200 °C
- **THEN** the brew target is 160 °C

#### Scenario: Not a number
- **WHEN** a target is NaN
- **THEN** the target is 0 and the heater is off

#### Scenario: Touch screen at the top of the range
- **WHEN** the target is 160 °C and the user presses the raise button
- **THEN** the target stays 160 °C

### Requirement: Stored steam and water targets are limited on write and on read
The steam and water target settings SHALL be limited to 0–160 °C when set and again when read, so a value stored by older firmware cannot leave the range.

#### Scenario: Out-of-range value from older firmware
- **WHEN** the stored steam target is 250
- **THEN** reading it gives 160

### Requirement: The sensor offset is within ±30 °C
The temperature offset setting SHALL be limited to −30 to +30 °C when set and when read.

#### Scenario: Offset above the range
- **WHEN** a client sets the temperature offset to 100
- **THEN** the offset is 30

### Requirement: The setpoint sent to the controller stays in range
The setpoint sent to the controller SHALL be the target plus the offset, limited to 0–160 °C. A target of 0 SHALL give a setpoint of 0 whatever the offset.

#### Scenario: Offset would pass the top of the range
- **WHEN** the target is 155 °C and the offset is 10
- **THEN** the setpoint is 160 °C

#### Scenario: Offset with the heater off
- **WHEN** the target is 0 and the offset is 10
- **THEN** the setpoint is 0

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

### Requirement: The controller limits every boiler setpoint it receives
A boiler setpoint the controller receives that is not a finite number or is negative SHALL be treated as 0, which means heater off. One above `MAX_BOILER_SETPOINT` (160 °C as the controller's sensor reads it, in `lib/GaggiMateController/src/peripherals/SetpointLimit.h`) SHALL be treated as that constant. The rule SHALL apply to every boiler, before the setpoint is stored or used.

#### Scenario: Setpoint in range
- **WHEN** the display sends a setpoint of 101 °C
- **THEN** the controller regulates to 101 °C

#### Scenario: Setpoint above the constant
- **WHEN** a boiler command carries a setpoint of 500 °C
- **THEN** the controller regulates to 160 °C and reports a setpoint of 160

#### Scenario: Setpoint at the constant
- **WHEN** a boiler command carries a setpoint of 160 °C
- **THEN** the controller regulates to 160 °C

#### Scenario: Not a number
- **WHEN** a boiler command carries a setpoint of NaN
- **THEN** the setpoint is 0 and the heater is off

#### Scenario: Infinite
- **WHEN** a boiler command carries a setpoint of positive infinity
- **THEN** the setpoint is 0 and the heater is off

#### Scenario: Negative
- **WHEN** a boiler command carries a setpoint of -5 °C
- **THEN** the setpoint is 0 and the heater is off
