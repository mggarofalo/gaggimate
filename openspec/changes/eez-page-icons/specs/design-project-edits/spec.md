## MODIFIED Requirements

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

## ADDED Requirements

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
