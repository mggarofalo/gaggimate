## Why

A flush is reached today by holding the start control for 0.4 s, which nothing on the screen says, and it pumps at once whether or not a portafilter is locked in. The owner asked for "a flush/refill button pair"; the synthesis (`gm-home-ux-synthesis`) gave Flush a button on the left of the brew page that asks first, made the hold on start ask too, and dropped the Refill button (another change makes the automatic refill visible). The owner: "other than that, looks great."

The caution to ask with now exists: `flush-from-confirm` added `DefaultUI::askFlush()`, which shows "Drip tray in place, no portafilter" with back and Flush, and which nothing calls yet. `home-controls` left the button's place and looks in its model.

## What Changes

- A Flush button on the left of the brew page, with the caption "Flush". It is amber while "Flush recommended" is among the warnings. A tap opens the flush caution; the caution's Flush pumps.
- A hold on the start control opens the same caution where it used to start the flush. **Behaviour change for the owner's habit:** a flush by holding start now takes a second touch.
- While the caution is up, the side buttons and dots are hidden and a left or right swipe is ignored, as over the warning confirmation.

Runs on the display only. `PROTOCOL_VERSION` does not change. No controller code changes. The hardware button's flush and the web UI's are untouched.

Out of scope: a Refill button; the caution's wording and looks; a flush from pages other than brew.

Upstream candidate: no.

## Capabilities

### New Capabilities

None.

### Modified Capabilities
- `home-controls`: the Flush button.
- `flush-from-confirm`: `askFlush` now has its two callers, and the hold on start asks.
- `mode-swipe`: a swipe is ignored while the flush caution is up.

## Impact

- `src/display/ui/default/HomeControls.cpp` (the button, its caption), `HomeControlsModel.h` (the caution hides the controls; the caption's place), `ModeSwipe.cpp`, `test/test_home_controls/`, `scripts/home_controls_simtest.py`.
- Edited upstream files: `src/display/ui/default/eez/actions.cpp` (hand-written; `action_on_flush` asks, and the flush itself moves to a new `startTouchFlush`), `src/display/ui/default/DefaultUI.cpp` (the two places that hand the caution its flush function, and the state passed to the controls).
