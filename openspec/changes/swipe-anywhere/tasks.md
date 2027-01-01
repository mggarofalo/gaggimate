## 1. Refactor (behaviour unchanged)

- [x] 1.1 `mode_menu::swipeOutcome` holds what a left or right swipe does and why not, with tests; `modeSwipe(step)` applies and returns it, and the gesture branch calls it through a thin adapter
- [x] 1.2 `TouchGuards.cpp` wraps the driver's `read_cb` and moves the press from its samples; landing on PRESSED and the reset at RELEASED stay
- [x] 1.3 The press is fed whole from the samples (`Press::feed`: it lands on the released-to-pressed edge) and a dragged press ends with `lv_indev_wait_release` at lift; the `feedback_cb` hook goes; tests in `test/test_touch_guard/`; the simulator's `hit` says what a press lands on

## 2. Fix

- [x] 2.1 A press is a tap, a hold or a drag, whichever came first, and a drag raises no long press; tests; `scripts/touch_guards_simtest.py` drags slowly off start

## 3. The swipe

- [x] 3.1 `src/display/core/Swipe.h` and `test/test_swipe/`; the press judges a drag once
- [x] 3.2 The wrapper acts on the verdict and logs every press that travelled; the `else` branch, its include and the adapter go
- [x] 3.3 The simulator's `touch` reports the last press (its `swipe` takes a duration and a pause); `scripts/mode_swipe_simtest.py`: starts on each button, the tick ring, the title, a page icon and bare screen, short, slow and paused drags, a diagonal, a hold first, swipe up, and every refusal

## 4. Checks and bookkeeping

- [x] 4.1 FORK.md, with what to look for in the log
- [ ] 4.2 The checks in FORK.md under "CI"; `openspec validate swipe-anywhere --strict`
