## 1. Refactor (behaviour unchanged)

- [x] 1.1 The size and the shade of a page dot come from `HomeControlsModel.h`, with tests; `HomeControls.cpp` draws what it says

## 2. The icons

- [x] 2.1 `scripts/svg_icons.py` with its self-test against upstream's images; a CI step runs the self-test and `--check`
- [x] 2.2 The model: sizes, the row above the title, shades, the mode of each icon; tests in `test/test_home_controls/`
- [x] 2.3 `page_icons.{c,h}` from the script; `HomeControls.cpp` draws them, restyling only on a change
- [x] 2.4 The simulator's `home` reports the icons and whether the row is clear of the title and the readouts; `scripts/home_controls_simtest.py` checks each page, grind offered and not, and the dimmed state

## 3. Checks and bookkeeping

- [x] 3.1 FORK.md
- [ ] 3.2 The checks in FORK.md under "CI"; `openspec validate page-icons --strict`
