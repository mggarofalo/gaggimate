## Why

The page icons above each mode page's title are the last thing `HomeControls.cpp` builds in code over the generated screens. It creates an image per offered page, places each from a row centre that depends on how many there are, swaps each image between two sizes, mixes four greys from the theme's colours, and rebuilds everything when the theme changes. The images are compiled from `page_icons.{c,h}`, which `scripts/svg_icons.py` writes at sizes it reads out of a C++ header. After `eez-home-controls` the side buttons are widgets of the design project; the icons can be too, and the module, the image files and the header-reading half of the icon script can go.

## What Changes

- `scripts/eez/fork_edits.py` gains one edit, `page_icons`: in each mode page's box of home controls, a centred row of four 40 px slots (grind, water, brew, steam), each with that page's icon. Which icon is the large one is fixed per page, since a page's own icon is always the shown one. The slots of pages that are not offered are hidden by the facts upstream's menu already hides its icons by (`system.grind_available`, `system.dual_boiler`), and a hidden slot takes no room, so the row centres itself.
- The eight images are bitmaps of the project, rendered by the script (the same bytes as `page_icons.c`).
- The greys are three theme colours added after upstream's, computed by the script for each theme as LVGL mixes the text colour over the background on the 16-bit display. Dimmed is the checked state, bound to `ui_flags.home_controls_waiting`.
- The script checks that the row stays inside the ring of dial ticks and clear of the side buttons.
- Deleted: `HomeControls.{h,cpp}`, `page_icons.{c,h}`, the page icon layout in `HomeControlsModel.h` with its host tests, and in `scripts/svg_icons.py` everything but the renderer and its self-test.
- CI's icon step runs the renderer's self-test only; there are no files for `--check` to compare.
- **No behaviour changes.** `scripts/home_controls_simtest.py` passes before and after, and screenshots are compared in three themes.

Runs on the display only. `PROTOCOL_VERSION` does not change.

Upstream candidate: no.

## Capabilities

### New Capabilities

None.

### Modified Capabilities
- `design-project-edits`: the page icons are part of the generated mode pages; an edit may add a theme colour.
- `home-controls`: where the page icons' sizes, place and shades are written down.

## Impact

- `eez-ui/gaggimate.eez-project` and the generated `src/display/ui/default/eez/` (eight new image files).
- `src/display/ui/default/HomeControlsModel.h`, `DefaultUI.cpp`, `test/test_home_controls/`, `sim/SimConsole.cpp`; four files deleted.
- `scripts/eez/fork_edits.py`, `scripts/svg_icons.py`, `.github/workflows/fork-ci.yml`, FORK.md, `docs/eez-ui.md`.
