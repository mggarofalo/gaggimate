## ADDED Requirements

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
