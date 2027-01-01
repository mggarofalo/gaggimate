The first build of this change (a stopwatch dial) is in the branch's history. These tasks are the rework to the design the owner chose.

## 1. Refactor (behaviour unchanged)

- [ ] 1.1 `src/display/core/TemperatureMargin.h`: the margin `WarningManager::sampleTemperature` computes, by name; `WarningManager.cpp` uses it

## 2. The model

- [ ] 2.1 `RadialShotTemperature.h`: the colour rule on whole degrees, the 1 s dwell, the wait after a change of target, the lowest and highest; tests for each scenario of the two temperature requirements
- [ ] 2.2 `RadialShotModel.h`: samples by elapsed time with gaps filled, the ring's span with overrun and early exit, the value scale with its growth and wipe, the plan with later phases re-anchored, peak and average, weight with and without a scale and a target, the words, and the numbers as text; tests for each scenario of those requirements
- [ ] 2.3 `RadialShotPaint.h`: the slot of a pixel on the open ring, a slot's description, the colour of a pixel from it, the centre's fill, the stop control and the dots, painting only what changed; tests that every pixel has one rule, for the bands, dashes, gaps and fill at known pixels, and that painting what changed equals a full repaint at every pass of scripted shots in both views

## 3. The view

- [ ] 3.1 `RadialShotDigits64.c` and `RadialShotDigits96.c` from LVGL's Montserrat Medium
- [ ] 3.2 `RadialShotView.{h,cpp}`: the labels of both layouts, the weight fill, the temperature colour, the stop control and dots, the swipe, the view a brew opens on; `DefaultUI` and `Settings.h` as the design lists
- [ ] 3.3 Web UI: the setting's three options and the eight catalogues
- [ ] 3.4 Simulator: replay of a recorded shot through the mock controller, console commands for a swipe and the scale, the view's state; `scripts/shot_view_simtest.py` covers the setting's three values, the swipe (and one that starts on the stop control), a brew seen late, the hidden containers, the stop control and the check, a shot with a scale, the light theme and error 4

## 4. Checks and bookkeeping

- [ ] 4.1 FORK.md lists the new paths and the edited upstream files; `sim/README.md` lists the commands
- [ ] 4.2 The checks in FORK.md under "CI"; `openspec validate radial-shot-view --strict`
