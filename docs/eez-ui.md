# Regenerating the display UI

The display's screens are designed in EEZ Studio. `eez-ui/gaggimate.eez-project` is the design; Studio generates `src/display/ui/default/eez/` from it (everything listed in `.eez-project-build` there; `actions.cpp` in the same folder is hand-written). Change the design and regenerate. Don't edit the generated files.

```sh
python3 scripts/eez/regenerate.py           # rewrite what the project changes
python3 scripts/eez/regenerate.py --check   # change nothing; exit 1 if the generated files are stale
```

Neither needs a person at the GUI. Both take about 40 seconds.

## What it needs

- EEZ Studio 0.29.0: `brew install --cask eez-studio` on macOS. Elsewhere, set `EEZ_STUDIO` to Studio's executable.
- Node 22 and `clang-format`.
- A desktop session. Studio is an Electron app and opens a hidden window, so macOS needs a logged-in user, and a Linux machine without a display would need `xvfb-run` (not tried).

The project file does not record which Studio version wrote it. 0.29.0 reproduces the committed files exactly, apart from layout. After changing Studio's version, run `--check` on an unchanged project first: anything it reports is the new version's doing.

## How it works

`scripts/eez/build-project.mjs` runs Studio's own `--build-project <file>` switch, which builds and quits. That switch leaves out two things the editor does, so the script loads `studio-main-hook.js` into Studio through its debugger port before Studio's first line runs, and that loads `studio-renderer-hook.js` into the hidden window. The installed app is not modified.

- **Fonts.** The switch opens the project in a store without a fonts cache, the font export fails on that, and Studio drops the error and then deletes the font sources of the last build. The hook gives the store the cache.
- **Checks.** The editor checks the project in the background; the switch does not, and says "No error and no warning detected" of any project. A button whose action does not exist would get an empty handler. The hook runs Studio's check first, and an error fails the build.

The script fails if either hook did not run, so a Studio release that moves these internals stops the build instead of quietly producing less. Both gaps are in Studio 0.29.0 and on its main branch as of 2027-01-01. If Studio fixes them, delete the hooks and call `--build-project` directly.

`scripts/eez/regenerate.py` builds a copy of the project in a temporary folder and copies over only the files that changed. Upstream ran clang-format over the generated files, and clang-format versions disagree, so files are compared after formatting and without regard to layout (white space outside literals, and how comments are wrapped). A file that differs only in layout is left alone. A file that did change is written as the installed clang-format lays it out, which for nine of the image and font files re-wraps a comment or two.

## The fork's edits to the project

The project is upstream's file, so the fork never edits it by hand. Every fork edit is a function in `scripts/eez/fork_edits.py` that only adds: a user widget, a widget at the end of a screen, a field at the end of a structure.

```sh
python3 scripts/eez/fork_edits.py                     # add what is missing
python3 scripts/eez/fork_edits.py --check             # change nothing; exit 1 if the project is not what the script makes (CI runs this)
python3 scripts/eez/fork_edits.py --check --upstream master   # also exit 1 unless the project is that commit's plus the script's edits
```

- **To add or change a fork widget**, change the script, run it, then run `regenerate.py` and look at the result in the simulator. The hand-written code sets facts (`ui_flags.refilling`); the project says what they show.
- **When a rebase conflicts in the project**, take the side being rebased onto for the whole file, which in a rebase is "ours", and run both scripts: `git checkout --ours eez-ui/gaggimate.eez-project && python3 scripts/eez/fork_edits.py && python3 scripts/eez/regenerate.py`. Conflicts in the generated files are resolved by that regeneration, never by merging them.
- A fork object's `objID` is a version 5 UUID of its place in the script (`refillNotice/panel`), so the script gives the same file every time, and on upstream's project it gives the committed project byte for byte. Nothing else in the project may come from the fork: `--check --upstream` fails if something does.
- If upstream renames a page, structure or widget an edit adds to, the script stops and names it.
- A fork widget that must line up with one of upstream's reads the place from it in the script (`back["top"]`, `dialog["width"]`); don't write upstream's number down.
- A position cannot be bound to an expression. To move a widget with a flag, bind its checked state and give that state a `translate_x` or `translate_y` style, as the flush answer does.
- A look is a style of an LVGL state: bind the checked or the disabled state to a flag and give that state its colours or opacity, as the side buttons do for amber and off. A disabled widget takes no press. A child does not take its parent's state, so a glyph that changes colour has the binding too.
- To draw a widget smaller than the area that takes its touches, give it the touch area's size and a negative `transform_width` and `transform_height`.
- A widget's place cannot be computed in the project, but a centred flex row places its children, and a hidden child takes no room: the page icons are such a row, so it centres itself whatever pages are offered.
- A colour the fork needs in every theme is a theme colour (`theme_color`), added after upstream's with a value for each theme; the generated code re-applies it when the theme changes.
- A layout rule that has to hold (a button clear of the dial ticks) is a check in the edit, which stops the script: see `home_controls`.
- A new action (`action(project, "onFlushBack")`) is declared in the generated `actions.h` and implemented by hand in `eez/actions.cpp`.

- An icon is a bitmap of the project: `icon_bitmap` renders an SVG file with `scripts/svg_icons.py`'s renderer and stores it as a PNG whose alpha channel Studio writes as the image.

What is in the project this way:

- the refill notice (`refillNotice`, on the brew, water and grind pages);
- the steam valve reminder's icon (`steamValve`, the last image of upstream's `warnings` widget, and the bitmap `steam-valve-20x20`);
- the flush answer on the brew page's confirm step (`confirmFlushButton`, `confirmFlushCaution`, and a checked state on upstream's `confirmBackButton` and `confirmIgnoreButton` that shifts them apart) and the flush caution (`flushPrompt`), with the actions `onFlushConfirm` and `onFlushBack`;
- the side buttons on the mode pages (`brewHomeControls` and its three siblings, with `brewStandbyButton` and the rest; the hidden flag on upstream's `profileSelectButton` and `settingsButton` and the centred `profileName`), with the action `onFlushAsk`;
- the page icons on the mode pages (`brewPageIcons` and its three siblings inside those boxes, the eight `page-*` bitmaps, and the theme colours `PageIcon`, `PageIconDim` and `PageIconShownDim`).

## Editing the project as text

The project is one JSON file, 1.4 MB and 17,000 lines. Fonts (the TTF files, base64) are 590 kB of it, the ten screens 305 kB, bitmaps 82 kB. A widget is 40 to 60 readable lines: type, position, size, flags, styles, event handlers, children.

- Write it as Studio does, or the diff is the whole file: `json.dumps(project, indent=2, ensure_ascii=False)`, no newline at the end. Python's `json` round-trips the file byte for byte that way.
- Every object has an `objID` (a UUID). A copied widget needs new ones throughout; `fork_edits.py` makes them.
- Things refer to each other by name: a button's `action`, an image's bitmap, a style's colour. The check catches a name that does not exist.
- A widget's `identifier` becomes a field of `objects` in `screens.h` (`railStandbyButton` becomes `objects.rail_standby_button`), which the hand-written code uses. Renaming or removing one breaks that code at compile time.
- Adding or removing a widget also rewrites the flow definition, a byte array in `ui.c`, so expect several hundred changed lines there.
- Nobody sees the result until it runs. Look at it in the simulator (`pio run -e display-sim -t run`) before trusting a position.
- `eez-ui/gaggimate.eez-project-ui-state` is the editor's window layout. The build does not read it.
