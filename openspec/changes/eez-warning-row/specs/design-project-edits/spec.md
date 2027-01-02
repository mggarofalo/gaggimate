## ADDED Requirements

### Requirement: The steam valve reminder's icon is part of the generated warning row
The steam valve reminder's icon (spec `steam-valve-reminder`) SHALL be an image of the design project's `warnings` user widget, after the row's other icons and at their size, with a bitmap the script that edits the project renders from `web/src/assets/warnings/steam-valve.svg`. The firmware SHALL say only whether the reminder is shown (`warnings.steamValveReminder`); the project SHALL hold the icon's place and its colour, the text colour.

#### Scenario: The reminder is pending
- **WHEN** the steam valve reminder is shown and the brew page or the menu is up
- **THEN** the generated row shows the icon in the text colour, after any other icon in the row

#### Scenario: The reminder is off or cleared
- **WHEN** the reminder is not shown
- **THEN** the icon is hidden and the row's other icons are placed as upstream places them

### Requirement: Firmware code names no numbered generated object
No firmware code SHALL refer to an object of the generated screens by a name the generator numbered (`objects.obj0__…`): such a name changes when a widget is added to the project. The simulator's console, which is test support, MAY.

#### Scenario: A widget is added before a placement of a user widget
- **WHEN** the project gains a widget that renumbers the generated names
- **THEN** the display's firmware builds and behaves as before
