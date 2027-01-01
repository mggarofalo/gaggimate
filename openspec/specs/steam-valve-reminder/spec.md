# steam-valve-reminder Specification

## Purpose

Defines when the display reminds the owner to close the steam valve before a brew. Upstream has no such warning. On a single-boiler machine the valve is opened by hand to steam, to draw water from the wand and to refill the boiler, and nothing senses it; a shot started with it open sends the water out of the wand. In the fork a pre-brew reminder, `steamValve`, is active after the machine has entered steam mode or run the pump in water mode, until a start from brew mode goes ahead, with its own level, which by default asks for confirmation before a brew. It is a reminder, not a condition: nothing can prove the valve closed, so it is never drawn as a warning or an error. When it is pending is in `src/display/core/SteamValveReminder.h`, how it is drawn and whether a brew asks in `src/display/core/WarningPolicy.h`; `WarningManager` and the web UI's `warnings.js` list it.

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
The warning SHALL have its own level setting (`warnSteamValve`), stored as 0, 1 or 2 as the other warning levels are, defaulting to 2. At 2 it SHALL show and a brew started while it is active SHALL ask for confirmation on the touch screen and in the web UI; at 1 it SHALL show and the brew SHALL start without asking; at 0 it SHALL not show. The web UI's settings SHALL offer the three as Off, Show and Ask first, under a heading of their own.

#### Scenario: Default
- **WHEN** the setting was never changed, the machine was in steam mode, and the owner starts a brew
- **THEN** the confirm step appears and lists "Close the steam valve"

#### Scenario: Ignored
- **WHEN** the level is 0 (Off) and the machine was in steam mode
- **THEN** a brew starts without a confirm step and no reminder shows

#### Scenario: Shown without asking
- **WHEN** the level is 1 (Show), the machine was in steam mode, and the owner starts a brew
- **THEN** the reminder's icon was on the brew screen and the brew starts without a confirm step

#### Scenario: A level stored before
- **WHEN** the display is updated with `warnSteamValve` stored as 2 (error, as it was called)
- **THEN** the setting reads Ask first and a brew after steaming asks for confirmation

#### Scenario: Touch screen icon
- **WHEN** the reminder is active and not off
- **THEN** the brew screen's warning row shows the reminder's own icon in the text colour, and the steam switch's icon is not shown

### Requirement: A reminder is not drawn as a fault
The steam valve reminder SHALL be a reminder, not a condition: on the touch screen and in the web UI it SHALL be drawn in the text colour, never in the colour of a warning or an error, whatever its level. The steam switch's icon SHALL light for the steam switch only. Every other warning SHALL be drawn and SHALL ask as before. The rule is `warning_policy::treat` in `src/display/core/WarningPolicy.h`.

#### Scenario: The steam switch
- **WHEN** the steam switch is on, its level is error, and the reminder is not active
- **THEN** the steam switch's icon shows red and the reminder's icon does not show

#### Scenario: On the web UI's home page
- **WHEN** the reminder is active at its default level
- **THEN** its icon among the active warnings is in the text colour

#### Scenario: Another warning at error level
- **WHEN** "Scale battery low" is active at error level and the owner starts a brew
- **THEN** the confirm step appears and the warning is drawn red, as before

### Requirement: The web UI's confirm dialog lists reminders apart from warnings
The web UI's confirm dialog SHALL list reminders under "Check these first:" and warnings under "The following warnings are currently active:", each only when it has something to list. When no error-level warning is listed its title SHALL be "Before you brew" and its button "Start brew"; otherwise they SHALL be "Start brew anyway?" and "Start anyway", as before.

#### Scenario: Only the reminder asks
- **WHEN** the reminder is active at its default level, no error-level warning is active, and the owner starts a brew from the web UI
- **THEN** the dialog's title is "Before you brew", "Close the steam valve" is listed under "Check these first:" in the text colour, and the button reads "Start brew"

#### Scenario: An error and the reminder
- **WHEN** the reminder and an error-level warning are both active and the owner starts a brew from the web UI
- **THEN** the dialog's title is "Start brew anyway?", the error is listed under "The following warnings are currently active:" in red, and "Close the steam valve" under "Check these first:" in the text colour
