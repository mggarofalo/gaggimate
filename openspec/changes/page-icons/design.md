## Context

`HomeControls.cpp` draws one disc per offered page under the title (`DOTS_Y` 127), the shown page's a pixel larger and brighter. The menu's four mode icons exist in the generated screens as 80 px alpha-only images (`img_mug_hot_alt_80x80` and three more). An earlier attempt to draw a generated alpha-only image smaller found that LVGL 8.4 draws nothing: `lv_draw_sw_transform` handles true-colour formats only.

## Decisions

**Pre-rendered images, one per icon and size, made by a script.** The owner's suggestion. `scripts/svg_icons.py` renders the SVG files upstream keeps in `eez-ui/icons/` (the source of the generated images) at the two sizes and writes `page_icons.c` and `page_icons.h` as LVGL alpha-only images. Rendering from the SVG at the final size is sharper than shrinking the 80 px image. The script is Python's standard library only, so it gives the same bytes on every machine and CI can check the files are up to date (`--check`); Inkscape, which upstream's `convert.sh` needs, is not on the CI image. Its `--self-test` renders eleven of upstream's icons at upstream's sizes and compares them with the generated images (mean difference under 1.5 of 255 a pixel), which is what says the renderer draws these files correctly. Alternatives: scaling at run time into RAM (6 kB of internal RAM for data that never changes, and a scaler to keep); a font of icons (`lv_font_conv` needs the icons as a font first); a canvas (true-colour buffers, 15 kB).

**The sizes are written down once.** `PAGE_ICON_SIZE` (24) and `PAGE_ICON_SIZE_SHOWN` (30) are in `HomeControlsModel.h`; the script reads them from there, and `HomeControls.cpp` fails to compile if an image is not the size the model lays out.

**Steam's icon is the wind icon turned a quarter clockwise**, as the generated image is (the self-test found it: the plain SVG does not match).

**Above the title.** Measured on the simulator: the readouts end at y 46 and the titles start at 91 or lower, on every page; under the title the water and steam pages leave 112 to 143 and the Grind title ends lower than the others. The row is centred at y 68 (`PAGE_ICONS_Y`), 40 px between icon centres, so four icons span 150 px where the ring of ticks leaves 226. The model does not repeat the generated positions of the title or the readouts: the simulator's console reports whether the row's area is clear of both labels on the page that is up, and the simulator test checks it on each page.

**Shades.** The shown page's icon is the text colour. The others are the text colour at 100/255 over the background, a mid grey on both themes. Dimmed: 140/255 and 45/255, as the dots were, so the shown page still stands out and the strip reads as unavailable.

**Indicators, not buttons.** The images are not clickable and a press falls through to the screen, so a swipe can start on them. A tappable Steam icon would be a one-touch way to start heating at the top of every page, beside the readouts people point at; the orchestrator's brief allowed it only "if making them tappable is free and safe".

**One image object per page, restyled only when something changes.** The view keeps what it last drew and touches LVGL only on a difference: `lv_obj_set_style_*` invalidates the object every time it is called, whatever the value.

## Upstream files edited

None. `.github/workflows/fork-ci.yml` is the fork's own.

## Risks

- **24 px line icons are thin** (strokes under 2 px). They are the menu's icons, so the shapes are known, and grey-on-black at that size is legible on the simulator; the panel may want `PAGE_ICON_SIZE` 28 and 35, which fit (the row then spans 167 px).
- **A regenerated EEZ UI that moves the title or the readouts** could put them under the row; the simulator test shows it.
- **An upstream change to one of the four SVG files** changes the page icon at the next run of the script; CI's `--check` fails until it is run.
