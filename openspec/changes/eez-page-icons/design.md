## Context

One icon per page a swipe offers, in page order (grind, water, brew, steam), centred as a row at y = 68 with 40 px between centres. The shown page's icon is 30 px in the text colour, the others 24 px and grey; while something runs all are darker. They take no touches. LVGL 8.4 draws nothing for a scaled alpha-only image, so each size is an image of its own.

## Decisions

**A flex row of slots, per page.** A widget's place cannot be computed in the project, but a centred flex row places what is in it, and a hidden child takes no room. Four 40 px slots in a 480 px row centre themselves at 240 - (n - 1) x 20 + 40 i for n shown, which is what `pageIconCentre` computed. Each slot holds one image, centred: 30 px in the slot of the page the row is on, 24 px in the others. On the grind page after the grinder is turned off the grind slot is hidden and the three left are all small and grey, as before. The trial and this change's screenshots show the same pixels for three and for four icons.

**Which pages are offered is read from the facts upstream's menu reads.** The grind slot is hidden by `!system.grind_available` and the water slot by `system.dual_boiler`. `DefaultUI` sets both from its `grindAvailable` and `dualBoiler` members, the two that `offeredModes()` passes to `mode_menu::offered`, so the row and the swipe cannot disagree about the facts. `mode_menu::offered` in `ModeMenu.h` states the same two rules for the swipe, and says of them that the generated menu hides its icons the same way; the row is now a second such place in the project. A flag per page computed from `mode_menu::offered` would give the same two facts a third name. The simulator test checks the row against what `modes` reports as offered, with and without a grinder; the simulator's mock machine has one boiler, so the two-boiler row is not exercised there (the host test that covered it tested the model function this change deletes).

**The greys are theme colours, computed by the script.** `PageIcon` (100 of 255 of the text colour over the background), `PageIconDim` (45) and `PageIconShownDim` (140) are added after upstream's eleven colours, with a value for each of the three themes. The script mixes as LVGL's `lv_color_mix` does at 16 bits (a 5-bit ratio on the packed colour) and writes the result so that `lv_color_hex` gives that 16-bit colour back exactly. The generated code re-applies them on a theme change, which is what the rebuild on a theme change was for. Opacity on the image would be simpler and is upstream's idiom elsewhere, but it blends per pixel through another path and would move some pixels by a step; that would be a visible change.

**Dimmed is the checked state.** Each image is checked by `ui_flags.home_controls_waiting` (a process runs), with the dimmed colour as its checked style. The flag is the one the side buttons' off look uses; the page icons dim on every mode page, the buttons that wait are on the brew page.

**The row's clearances are checked by the script.** The host test held the row inside the ticks and clear of the side buttons' touch areas; `page_icons` checks the same two things with the same margins, for two, three and four icons, from the rail `home_controls` computes and the ticks' inner edge it works out.

**`svg_icons.py` becomes the renderer.** It no longer writes files: `fork_edits.py` imports `read_svg` and `render`. Its self-test, which holds the renderer to upstream's own images, stays and stays in CI. `--check` and the table of outputs go.

## Upstream files edited

- `eez-ui/gaggimate.eez-project`: by the script (a row in each of the fork's own boxes, eight bitmaps, three colours with a value in each theme). Generated files regenerated.
- `src/display/ui/default/DefaultUI.cpp`: the fork's block in `loop()` loses its call.

## Risks / Trade-offs

- Upstream adds a theme → the script gives it the three colours too, mixed from its own text and background.
- Upstream adds a theme colour → rerunning the script on upstream's file puts the fork's three after it; the generated `COLOR_ID_*` names keep hand-written code right.
- The generated tick evaluates four more hidden flags and four more checked states on each mode page per pass; the old code compared one small structure.
