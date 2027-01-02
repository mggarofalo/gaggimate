## Why

The steam valve reminder's icon is added to upstream's generated warning row at run time. `WarningRowIcons.cpp` finds each row through a generated object name (`objects.obj0__steam_switch_on`, `obj1__…`), which renumbers when the project changes, appends an image, and hides, shows and colours it on every pass. Its image is compiled from a file of its own, and `scripts/svg_icons.py` reads the size to make it at from one of upstream's generated image files with a regular expression. Since `eez-refill-notice` the fork can put a widget into the design project instead, and all of that can go.

## What Changes

- `scripts/eez/fork_edits.py` gains one edit: the icon as a bitmap of the project (`steam-valve-20x20`, rendered from `web/src/assets/warnings/steam-valve.svg` by `scripts/svg_icons.py`'s renderer), an image widget after the last icon of the `warnings` user widget, and a field `steamValveReminder` after the last of the `Warnings` structure. The icon's size is read from the row's own icons in the project.
- `DefaultUI::updateWarnings` sets that field as it sets upstream's.
- Deleted: `src/display/ui/default/WarningRowIcons.{h,cpp}`, `warning_icons.{c,h}`, and in `scripts/svg_icons.py` the warning icon output and the function that read a size out of a generated file.
- **No behaviour changes.** The icon is the same image, byte for byte, in the same place and colour, shown at the same times. `scripts/valve_reminder_simtest.py` passes before and after and its screenshots are compared.

Not done, and why: grouping reminders apart from warnings on the touch screen's confirm step. It would change what the owner reads there, so it is not part of a refactor, and the generated dialog has no room for it (design.md).

Runs on the display only. `PROTOCOL_VERSION` does not change.

Upstream candidate: no.

## Capabilities

### New Capabilities

None.

### Modified Capabilities
- `design-project-edits`: the steam valve reminder's icon is part of the generated warning row.

## Impact

- `eez-ui/gaggimate.eez-project` (one bitmap, one widget, one field added) and the generated `src/display/ui/default/eez/` (`screens.{c,h}`, `structs.h`, `images.{c,h}`, one new image file, `ui.{c,h}`).
- `src/display/ui/default/DefaultUI.cpp`, `sim/SimConsole.cpp`, `scripts/svg_icons.py`, `scripts/eez/fork_edits.py`; four files deleted.
- FORK.md, `docs/eez-ui.md`.
