## 1. Refactor (behaviour unchanged)

- [x] 1.1 None needed: the hook is one new call in `DefaultUI::loop()`, and the flag, the action and the images it uses already exist

## 2. The model

- [x] 2.1 `src/display/ui/default/RadialShotModel.h`: the period rule, samples placed by elapsed time with gaps filled, the two radius scales, the plan with re-anchoring and clearing at the end, the rim track and pips, peak and average; `test/test_radial_shot/` covers each scenario of the time, rings, plan and rim requirements
- [x] 2.2 The rasteriser in the same header: the fixed-point slot edges, the slot of a pixel, the colour of a pixel, painting a box, the bounding box of a slot range; tests for the sine table against `sin`, every dial pixel having exactly one slot, painting a sample's box being equal to a full repaint at every step of a scripted shot (60 s dial, rescale, 120 s dial, phase changes, finish), and the size of a sample's box

## 3. The view

- [x] 3.1 `src/display/ui/default/RadialShotView.{h,cpp}`: the canvas and its one buffer, the numbers and the stop control, the three hidden flags from one boolean, the delete hook, the theme, the bench flag; `DefaultUI::loop()` calls it
- [x] 3.2 `StackMonitorPlugin` reports `DefaultUI::loop`
- [x] 3.3 Simulator: a `shotview` console command that prints the view's state; `scripts/shot_view_simtest.py` covers chart mode showing the view and hiding the containers, progress mode unchanged, the mode changing while the screen is open, the stop control, the finished state and its check, and error 4 during a shot replacing the view; screenshots at several moments of a shot
- [x] 3.4 What an independent review of the branch found: the brew's state copied under the process lock and everything else done outside it, no log on the drawing paths outside a bench build, only the changed slots written and a quadrant's box at a time, planned pips kept apart from the pips of phases that began, label text in the view's own buffers, a brew seen late left to the generated screen, the peak and the average past 120 s; a native test or a simulator check for each

## 4. Checks and bookkeeping

- [x] 4.1 FORK.md lists the new paths and edited files; the suite is named in `platformio.ini`; `sim/README.md` lists the command
- [x] 4.2 The checks in FORK.md under "CI"; `openspec validate radial-shot-view --strict`
