## Why

The side buttons on the mode pages are the last fork widgets built in code over the generated screens. `HomeControls.cpp` creates each disc, glyph and caption at run time, restyles all of them on every pass of the UI loop, rebuilds them when the theme changes, and re-hides two of upstream's icons on the brew page every pass. Their places are a hand-typed table in `HomeControlsModel.h` that a host test recomputes from the rail's constants, checked against `TICKS_INNER 206 (measured)` and `START_X`/`START_Y`, which repeat generated positions (and `START_Y`, 372, is not where the start control is: the project says 370).

The orchestrator chose, from two independent design opinions and their synthesis (`4-design-synthesis.md` in the worker's evidence): the rules for which control is shown and live stay in C++ with their host tests, the project holds the widgets and their looks, and the rail is written down once, in the script that edits the project. A trial first showed the move can be made without changing a pixel (`note-2-trial.md`).

## What Changes

- `scripts/eez/fork_edits.py` gains one edit, `home_controls`: on each mode page a box with the standby button, and on the brew page also profile, adjust and Flush with its caption. The rail (`RAIL_RADIUS`, `RAIL_STEP_DEG`) is there and nowhere else; the script computes the centres and stops if a button would come too near the dial ticks, another button or the start control. The start control's place is read from upstream's widget; where the ticks end is worked out from upstream's meter, with a stop if the meter changes.
- The looks are styles of LVGL states in the project: off is the disabled state (30 % and no taps), amber the checked state, pressed the pressed state. A button is a 64 px object drawn 60 px, so picture and touch area are both in the project.
- The firmware sets three flags from `HomeControlsModel.h`: the controls show, the ones that wait for a process are off, Flush is amber. `look()` and its host tests stay; the geometry leaves the header and its test.
- Upstream's two icons beside the profile's name are hidden in the project, and the name centred there, in place of code that did both on every pass.
- A new action, `onFlushAsk`, for the Flush button (it called `DefaultUI::askFlush` through a local function).
- The page icons stay in `HomeControls.cpp` for now, which shrinks to them; they move in the next change.
- **No behaviour changes.** `scripts/home_controls_simtest.py` passes before and after, and screenshots are compared in three themes.

Runs on the display only. `PROTOCOL_VERSION` does not change.

Upstream candidate: no.

## Capabilities

### New Capabilities

None.

### Modified Capabilities
- `design-project-edits`: the side buttons are part of the generated mode pages; an edit may hide a widget of upstream's.
- `home-controls`: where the standby button's place is written down.

## Impact

- `eez-ui/gaggimate.eez-project` and the generated `src/display/ui/default/eez/`.
- `src/display/ui/default/HomeControlsModel.h`, `HomeControls.{h,cpp}`, `DefaultUI.cpp`, `eez/actions.cpp`, `test/test_home_controls/`, `sim/SimConsole.cpp`.
- `scripts/eez/fork_edits.py`, `scripts/home_controls_simtest.py` (comments), FORK.md, `docs/eez-ui.md`.
