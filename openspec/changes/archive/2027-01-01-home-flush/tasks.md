## 1. Refactor (behaviour unchanged)

- [x] 1.1 `startTouchFlush` holds `action_on_flush`'s body and is what the two flush panels run; `action_on_flush` calls it

## 2. Asking first

- [x] 2.1 `action_on_flush` opens the caution; the model hides the controls while it is up and places the caption; `ModeSwipe.cpp` ignores a swipe then; tests in `test/test_home_controls/`
- [x] 2.2 The Flush button and its caption in `HomeControls.cpp`
- [x] 2.3 `scripts/home_controls_simtest.py`: the button, amber before a flush and not after, tap and hold open the caution and pump nothing, the caution's Flush pumps, a swipe is ignored over it

## 3. Checks and bookkeeping

- [x] 3.1 FORK.md
- [x] 3.2 The checks in FORK.md under "CI"; `openspec validate home-flush --strict`
