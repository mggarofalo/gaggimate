# steam-valve-reminder Specification

## Purpose

Defines when the display reminds the owner to close the steam valve before a brew. Upstream has no such warning. On a single-boiler machine the valve is opened by hand to steam, to draw water from the wand and to refill the boiler, and nothing senses it; a shot started with it open sends the water out of the wand. In the fork a pre-brew warning, `steamValve`, is active after the machine has entered steam mode or run the pump in water mode, until a start from brew mode goes ahead, with its own level, error by default, so that a brew asks for confirmation. The rule is in `src/display/core/SteamValveReminder.h`; `WarningManager` and the web UI's `warnings.js` list the warning.

## Requirements

### Requirement: The display reminds the owner to close the steam valve after steaming or drawing water
The display SHALL have a pre-brew warning with key `steamValve` and label "Close the steam valve". It SHALL be active from the moment the machine enters steam mode, or the pump is started in water mode, until a start from brew mode goes ahead. Entering water mode without running the pump SHALL NOT make it active. The rule is in `src/display/core/SteamValveReminder.h`. Nothing senses the valve; the warning means it may be open.

#### Scenario: After steaming
- **WHEN** the machine was in steam mode and is back in brew mode
- **THEN** the warning is active

#### Scenario: After drawing water
- **WHEN** the pump was started in water mode and the machine is back in brew mode
- **THEN** the warning is active

#### Scenario: Passing through water mode
- **WHEN** the machine entered water mode and left it without the pump being started
- **THEN** the warning is not active

#### Scenario: Nothing used the valve
- **WHEN** the machine has only been in standby, brew and grind mode since the display started
- **THEN** the warning is not active

#### Scenario: Standby does not clear it
- **WHEN** the machine was in steam mode, went to standby and woke up
- **THEN** the warning is still active

#### Scenario: Dual boiler
- **WHEN** the machine has a dual boiler, which never enters steam or water mode and so never runs the pump in it
- **THEN** the warning is never active

### Requirement: A brew that goes ahead clears the reminder
The display SHALL clear the warning when a start from brew mode goes ahead: one that needed no confirmation, or one the owner confirmed. It SHALL NOT clear it when the owner declines the confirmation, or when a flush runs.

#### Scenario: Confirmed
- **WHEN** the warning is active at error level, the owner starts a brew and answers the confirm step with start
- **THEN** the brew starts, and the next start shows no steam valve warning

#### Scenario: Declined
- **WHEN** the owner answers the confirm step with back
- **THEN** no brew starts and the warning is still active

#### Scenario: Flush
- **WHEN** the warning is active and a flush runs
- **THEN** the warning is still active

#### Scenario: Once per use
- **WHEN** a brew has gone ahead and the machine has not been in steam or water mode since
- **THEN** a second brew starts without the warning

### Requirement: The reminder has its own level and asks for confirmation by default
The warning SHALL have its own level setting (`warnSteamValve`: ignore, warn, error), shown with the other warning levels in the web UI's settings, and the level SHALL default to error, so that a brew started while the warning is active asks for confirmation on the touch screen and in the web UI. At warn level it SHALL show as the other warnings do and start the brew without asking; at ignore it SHALL not show.

#### Scenario: Default
- **WHEN** the setting was never changed, the machine was in steam mode, and the owner starts a brew
- **THEN** the confirm step appears and lists "Close the steam valve"

#### Scenario: Ignored
- **WHEN** the level is ignore and the machine was in steam mode
- **THEN** a brew starts without a confirm step and no warning shows

#### Scenario: Touch screen icon
- **WHEN** the warning is active and not ignored
- **THEN** the brew screen shows the steam switch's warning icon in the level's colour
