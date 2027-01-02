# design-project-edits Specification

## Purpose

Defines how the fork's widgets get onto upstream's generated touch screens. The screens are generated from upstream's design project, `eez-ui/gaggimate.eez-project`. The fork adds its widgets to that project with a script, `scripts/eez/fork_edits.py`, so that a rebase conflict in the project is resolved by running the script on upstream's file, and regenerates `src/display/ui/default/eez/` from it (`docs/eez-ui.md`). Hand-written code then says only what is the case; the project says what that shows.

## Requirements

### Requirement: Fork edits to the design project are made by a script that only adds
Every difference between the fork's `eez-ui/gaggimate.eez-project` and upstream's SHALL be made by `scripts/eez/fork_edits.py`. Each edit SHALL only add: a user widget, a widget after a last child, a structure field, an action, a bitmap, a theme colour, or, on a widget of upstream's that has none, a bound state with its style, the hidden flag or a text alignment. Run on upstream's project the script SHALL give the fork's byte for byte, and run on the fork's it SHALL change nothing.

#### Scenario: A rebase conflicts in the project
- **WHEN** upstream's project is taken whole and the script is run on it
- **THEN** the project holds upstream's changes and every fork edit, and each fork object has the id it had before

#### Scenario: A name the script needs is gone
- **WHEN** the project has no page, structure or widget an edit adds to
- **THEN** the script names it, exits with an error and writes nothing

#### Scenario: Upstream already uses the state
- **WHEN** a widget of upstream's that an edit gives a checked state already has one that is not the fork's
- **THEN** the script names the widget, exits with an error and writes nothing

#### Scenario: Upstream hides the widget by a rule
- **WHEN** a widget of upstream's that an edit hides has a hidden expression of upstream's
- **THEN** the script names the widget, exits with an error and writes nothing

#### Scenario: Upstream adds a theme
- **WHEN** upstream's project has a theme the fork's did not and the script is run on it
- **THEN** that theme has a value for each of the fork's colours

### Requirement: The project can be checked against the script
`scripts/eez/fork_edits.py --check` SHALL change nothing and exit 1 when the project is not what the script makes of it. With `--upstream <commit>` it SHALL also exit 1 when the project is not that commit's project plus the script's edits. CI SHALL run `--check`.

#### Scenario: The project is current
- **WHEN** `scripts/eez/fork_edits.py --check` runs on the committed project
- **THEN** it exits 0 and the file is unchanged

#### Scenario: A hand edit
- **WHEN** the project differs from upstream's in something the script did not make
- **THEN** `--check --upstream <upstream's commit>` exits 1

### Requirement: The refill notice is part of the generated screens
The boiler refill's notice (spec `boiler-refill`) SHALL be a user widget of the design project, `refillNotice`, placed on the brew, water and grind pages and created by the generated code. The firmware SHALL say only whether a refill runs and whether standby follows it (`ui_flags.refilling`, `ui_flags.standby_follows_refill`); the project SHALL hold the notice's words, place, size and colours and what those flags show. No hand-written code SHALL create, place or style it.

#### Scenario: A refill on the brew page
- **WHEN** a refill runs while the brew page is up
- **THEN** the generated widget shows, as `boiler-refill` describes, and hides when the refill ends

#### Scenario: A page that comes up during a refill
- **WHEN** the water or grind page is chosen while a refill runs
- **THEN** its notice shows from the first frame the page is drawn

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

### Requirement: The flush answer and the flush caution are part of the generated brew page
The "Flush" button and the caution on the confirm step, and the flush caution on its own (spec `flush-from-confirm`), SHALL be widgets of the design project, placed from upstream's own widgets: no fork file SHALL repeat a position or size of the generated confirm step. Upstream's back and start buttons SHALL be shifted apart by a style of their checked state. The firmware SHALL say only whether a flush is offered and whether the caution is up (`ui_flags.flush_offered`, `ui_flags.flush_prompt`).

#### Scenario: A flush is offered
- **WHEN** the confirm step is up and lists "Flush recommended"
- **THEN** the generated step shows "Flush" and the caution, and back and start are 45 px further out than upstream places them, picture and press area both

#### Scenario: No flush to offer
- **WHEN** the confirm step is up without "Flush recommended"
- **THEN** back and start are where upstream places them and nothing lies between them

#### Scenario: Upstream moves the buttons' row
- **WHEN** upstream's project puts the confirm step's buttons on another row and the script and the regeneration are run
- **THEN** the fork's "Flush" buttons are on that row

### Requirement: A press on "Flush" waits for the touch guards' settle time
A press on either "Flush" button SHALL do nothing for `SETTLE_MS` (`src/display/core/TouchGuard.h`) after the button appeared. No other constant SHALL hold that time.

#### Scenario: Double tap on start
- **WHEN** the confirm step appears between two quick taps on start
- **THEN** the second tap, which lands on "Flush", starts no flush

### Requirement: The side buttons are part of the generated mode pages
The standby, profile, adjust and Flush buttons (spec `home-controls`) SHALL be widgets of the design project, created by the generated code. Their looks SHALL be styles of LVGL states in the project: off the disabled state, amber the checked state. The firmware SHALL set only whether the controls show, whether those that wait for a process are off, and whether Flush is amber (`ui_flags.home_controls`, `home_controls_waiting`, `flush_amber`), from `look()` in `HomeControlsModel.h`.

#### Scenario: Water runs
- **WHEN** water is being dispensed on the water page
- **THEN** the generated standby button is live

#### Scenario: A flush is recommended
- **WHEN** the brew page is shown, nothing runs and "Flush recommended" is among the warnings
- **THEN** the generated Flush button, its glyph and its caption are in the warning colour

### Requirement: The rail is written down once, with its clearances
Where the side buttons sit SHALL be computed by `scripts/eez/fork_edits.py` from one radius and one step, and no other file SHALL hold a button's place. The script SHALL stop, writing nothing, when a button's touch area would come within 10 px of the ring of dial ticks or 30 px of another's, or the standby button within 130 px of the start control, whose place it SHALL read from upstream's widget. It SHALL stop when upstream's dial meter is not the one the ticks' inner edge was worked out for.

#### Scenario: The rail is moved too far out
- **WHEN** the radius is raised until a touch area would reach the ticks and the script is run
- **THEN** it names the button, exits with an error and writes nothing

#### Scenario: Upstream moves the start control
- **WHEN** upstream's project puts the start control within 130 px of the standby button and the script is run on it
- **THEN** it exits with an error

### Requirement: The page icons are part of the generated mode pages
The page icons (spec `home-controls`) SHALL be widgets of the design project: a centred row per mode page with one slot per page, hidden where the page is not offered. Their images SHALL be bitmaps the script renders from the menu icons' SVG files, their greys theme colours it computes from each theme's text and background, and dimmed their checked state, bound to `ui_flags.home_controls_waiting`. No hand-written code SHALL create, place, size or colour a page icon.

#### Scenario: Three pages
- **WHEN** Grind is not offered and the brew page is shown
- **THEN** the generated row shows water, brew and steam, centred, with brew's the larger and in the text colour

#### Scenario: The theme changes
- **WHEN** the theme is changed while a mode page exists
- **THEN** the icons take the new theme's greys without being rebuilt

### Requirement: The row of page icons keeps its clearances
`scripts/eez/fork_edits.py` SHALL stop, writing nothing, when the row of page icons, for any number of pages from two to four, would reach the ring of dial ticks or a side button's touch area.

#### Scenario: The row is moved onto a button
- **WHEN** the row's height on the glass is changed so that an icon would overlap a side button's touch area and the script is run
- **THEN** it exits with an error and writes nothing
