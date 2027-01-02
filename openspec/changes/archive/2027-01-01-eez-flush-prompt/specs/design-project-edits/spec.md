## MODIFIED Requirements

### Requirement: Fork edits to the design project are made by a script that only adds
Every difference between the fork's `eez-ui/gaggimate.eez-project` and upstream's SHALL be made by `scripts/eez/fork_edits.py`. Each edit SHALL only add to upstream's project: a user widget, a widget after a last child, a field after a structure's last, an action, a bitmap, or a bound state with a style for it on a widget of upstream's that has none. Run on upstream's project the script SHALL give the fork's project byte for byte, and run on the fork's it SHALL change nothing.

#### Scenario: A rebase conflicts in the project
- **WHEN** upstream's project is taken whole and the script is run on it
- **THEN** the project holds upstream's changes and every fork edit, and each fork object has the id it had before

#### Scenario: A name the script needs is gone
- **WHEN** the project has no page, structure or widget an edit adds to
- **THEN** the script names it, exits with an error and writes nothing

#### Scenario: Upstream already uses the state
- **WHEN** a widget of upstream's that an edit gives a checked state already has one that is not the fork's
- **THEN** the script names the widget, exits with an error and writes nothing

## ADDED Requirements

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
