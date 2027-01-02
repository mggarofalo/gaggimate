## Why

The fork's additions to the touch screen are built in code over upstream's generated screens: each module creates LVGL objects at run time, repeats positions from the generated files and finds its place among generated objects. The generated screens come from a design project (`eez-ui/gaggimate.eez-project`), and since `scripts/eez/regenerate.py` the fork can rebuild them from it with nobody at the GUI. So a fork widget can be part of the design, created by the generated code like upstream's own, and the hand-written code can keep only the facts the design asks for.

The project is upstream's file, though: an edit made by hand in a 17,000-line JSON file is lost or mangled at the first rebase that conflicts there.

## What Changes

- New `scripts/eez/fork_edits.py`: every fork edit to the design project is a function in it that only adds (a user widget, a widget at the end of a screen, a field at the end of a structure). Run on upstream's project it gives the fork's, byte for byte; run on the fork's it changes nothing. A conflict in the project is resolved by taking upstream's file and running it.
- The refill notice moves into the project as the first such edit: a user widget `refillNotice` placed on the brew, water and grind pages, shown by two new flags the firmware sets (`ui_flags.refilling`, `ui_flags.standby_follows_refill`). `src/display/ui/default/RefillNotice.{h,cpp}` are deleted.
- **No behaviour changes.** The notice has the same words, place, size and colours, takes the same taps and shows at the same times. `scripts/refill_simtest.py` passes before and after, and its screenshots are compared.
- CI runs `scripts/eez/fork_edits.py --check` (Python's standard library only). It does not regenerate: that needs EEZ Studio and a desktop session.

Out of scope: the warning row, the flush prompt and the home controls (changes of their own, after this one); any change to what the notice says or when.

Runs on the display only. `PROTOCOL_VERSION` does not change.

Upstream candidate: no. The script is the fork's way of carrying edits to upstream's project.

## Capabilities

### New Capabilities
- `design-project-edits`: how the fork's widgets get into upstream's design project and stay there across a rebase.

### Modified Capabilities

None. `boiler-refill` keeps every requirement; its purpose line, which names the file that draws the notice, is corrected.

## Impact

- `eez-ui/gaggimate.eez-project` (upstream's file: three widgets, one user widget and two structure fields added) and the generated `src/display/ui/default/eez/` (`screens.{c,h}`, `structs.h`, `ui.{c,h}`).
- `src/display/ui/default/DefaultUI.cpp` (three calls become two flags), `sim/SimConsole.cpp` (reads the generated widget), `RefillNotice.{h,cpp}` deleted.
- `scripts/eez/fork_edits.py`, `docs/eez-ui.md`, `.github/workflows/fork-ci.yml`, FORK.md, `openspec/specs/boiler-refill/spec.md` (purpose line).
