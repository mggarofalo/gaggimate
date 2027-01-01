## 1. The model

- [x] 1.1 `src/display/ui/default/HomeControlsModel.h`: the buttons' places, the dots, and `look()`; `test/test_home_controls/` holds the places to the rim, the ticks and each other, and covers each page and state

## 2. The view

- [x] 2.1 `src/display/ui/default/HomeControls.{h,cpp}` builds the buttons and dots over the page's screen and hides the brew page's two icons; `DefaultUI::loop` calls it
- [x] 2.2 Simulator: `home` on the console; `scripts/home_controls_simtest.py` covers each page, the three buttons, the dots with and without Grind, a running process, the adjust view, and that the old icons stay hidden

## 3. Checks and bookkeeping

- [x] 3.1 FORK.md lists the new paths and edited upstream files; the suite is named in `platformio.ini`
- [x] 3.2 The checks in FORK.md under "CI"; `openspec validate home-controls --strict`
