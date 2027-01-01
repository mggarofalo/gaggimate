## Why

The owner, after first use of the mode pages on the panel: "can we replace the dots with water/brew/steam icons and make the selected one white and 25% larger and the deselected ones grey?" The dots say how many pages there are and which is shown, but not what the neighbouring pages are, so a swipe is a guess.

## What Changes

- The page dots become page icons: one per page a swipe offers, in page order, each the icon the menu shows for that mode (grind, water, brew, steam). The shown page's icon is in the text colour and 30 px; the others are grey and 24 px, so the shown one is 25 % larger.
- The row moves from under the title to above it, between the temperature and pressure readouts and the title, at the same place on every page. Under the title there are 31 px between the title and the thermometer on the water and steam pages, and the Grind title sits lower still, so a 30 px icon does not fit there.
- While a swipe would be ignored (something runs) every icon is dimmed; the shown page's stays the brighter and the larger.
- The icons are indicators and take no touches. A tap on Steam's icon would start heating; changing page stays a swipe or the menu.
- The icons are images of their own, rendered from the SVG files in `eez-ui/icons/` by a new script and compiled in (owner: "probably just scale them ourselves and load separate icon files into the firmware, I'd guess"). LVGL 8.4 draws nothing for a scaled alpha-only image, and the generated screens carry these icons at 80 px only. Flash cost: 5,904 bytes of image data.

Runs on the display only. `PROTOCOL_VERSION` does not change. No controller code changes.

Out of scope: making the icons tappable; the menu; the swipe itself (`swipe-anywhere`).

Upstream candidate: no (upstream has no mode pages).

## Capabilities

### New Capabilities

None.

### Modified Capabilities
- `home-controls`: page icons replace the page dots, above the title.

## Impact

- New `scripts/svg_icons.py` and its output `src/display/ui/default/page_icons.{c,h}`; a step in `.github/workflows/fork-ci.yml` that checks the output is up to date and that the renderer still reproduces upstream's images.
- `src/display/ui/default/HomeControlsModel.h` (sizes, places, shades), `HomeControls.{h,cpp}` (draws images), `test/test_home_controls/`, `sim/SimConsole.cpp` (`home` reports the icons and whether their row is clear of the title and the readouts), `scripts/home_controls_simtest.py`.
- No upstream file is edited.
