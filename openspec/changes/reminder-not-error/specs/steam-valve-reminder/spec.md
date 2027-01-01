## MODIFIED Requirements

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

## ADDED Requirements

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
