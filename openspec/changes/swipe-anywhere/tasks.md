## 1. Refactor (behaviour unchanged)

- [ ] 1.1 `mode_menu::swipeOutcome` holds what a left or right swipe does and why not, with tests; `modeSwipe(step)` applies and returns it, and the gesture branch calls it through a thin adapter
- [ ] 1.2 `TouchGuards.cpp` wraps the driver's `read_cb` and moves the press from its samples; landing on PRESSED and the reset at RELEASED stay

## 2. Fixes

- [ ] 2.1 The press lands where the finger lands (the raw released-to-pressed edge): `Press::feed`, tests in `test/test_touch_guard/`; `scripts/touch_guards_simtest.py` drags from bare screen onto start
- [ ] 2.2 A dragged press ends with `lv_indev_wait_release` at lift, from the wrapper; the `feedback_cb` hook goes
- [ ] 2.3 A press is a tap, a hold or a drag, whichever came first; a drag raises no long press; tests; the simulator test drags slowly off start

## 3. The swipe

- [ ] 3.1 `src/display/core/Swipe.h` and `test/test_swipe/`; the press judges a drag once
- [ ] 3.2 The wrapper acts on the verdict and logs every press that travelled; the `else` branch, its include and the adapter go
- [ ] 3.3 The simulator's `swipe` takes a duration and a pause and `touch` reports the last press; `scripts/mode_swipe_simtest.py`: starts on each button, the tick ring, the title, a page icon and bare screen, short, slow and paused drags, a diagonal, a hold first, swipe up, and every refusal

## 4. Checks and bookkeeping

- [ ] 4.1 FORK.md, with what to look for in the log
- [ ] 4.2 The checks in FORK.md under "CI"; `openspec validate swipe-anywhere --strict`
