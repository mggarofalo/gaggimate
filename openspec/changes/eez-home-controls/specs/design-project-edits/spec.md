## MODIFIED Requirements

### Requirement: Fork edits to the design project are made by a script that only adds
Every difference between the fork's `eez-ui/gaggimate.eez-project` and upstream's SHALL be made by `scripts/eez/fork_edits.py`. Each edit SHALL only add: a user widget, a widget after a last child, a structure field, an action, a bitmap, or, on a widget of upstream's that has none, a bound state with its style, the hidden flag or a text alignment. Run on upstream's project the script SHALL give the fork's byte for byte, and run on the fork's it SHALL change nothing.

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

## ADDED Requirements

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
