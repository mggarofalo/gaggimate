## Why

The independent review of the `swipe-anywhere` work (PR #33) found three ways a meant swipe can still do nothing, and one change of behaviour that was never written down. The owner's complaint was "it feels like the screen is nonresponsive", so each dead case matters.

- **An arc.** A drag got its verdict once, 60 px out, and diagonal was final: a thumb that arcs (62 px left and 33 up), then runs level to 150 px, changed no page.
- **A flick.** The display reads the touch screen every 30 to 58 ms on the panel (the UI task sleeps 25 ms a pass and LVGL's read is due every 30 ms, so a read comes every pass or every second one) and about every 45 ms in the simulator. A finger that lifts while it is still moving was last seen up to one read before the lift, short of where it got to. Measured on the simulator with a stroke that lifts on its last move (`flick-before.txt` in the worker's evidence): 70 px changed page in 4 of 48 tries, whatever its speed; 100 px in 80 ms, 5 of 8. With the change (`flick-after.txt`): 70 px in 0.14 s or slower, 24 of 24; 70 px in 0.1 s, 7 of 8; 40 px, 0 of 40. The simulator's strokes had always rested 120 ms before lifting, so no test saw it.
- The panel's touch driver reports no point when the finger is up (`TouchClassCST816::getPoint` returns 0, and LVGL repeats the last pressed point), so there is no lift position to judge. The reviewer's fix ("judge the lift position too") would pass in the simulator, whose driver does give one, and do nothing on the panel.
- **Unrecorded:** since `swipe-anywhere`, a slide along the pairing panel's "Require pairing" switch no longer toggles it. A travelled press ends with PRESS_LOST; before, the fork's reset came after LVGL had toggled the switch at RELEASED. That follows the `touch-guards` rule ("ends without a click on any widget") and stays, by the orchestrator's choice, but it arrived inside a commit labelled refactor (`The press is fed whole from the touch driver's samples`) and no spec or test said so.

## What Changes

- A drag that is 60 px out but slanting is judged again on every sample until it has a direction or lifts. A direction, once given, still stands.
- A drag that lifts with no direction is judged once more at the lift, at the point it would have reached by the read that found it lifted had it kept the speed of its last step, and never more than that one step further. A drag that stopped before it lifted gains nothing by this; a tap that slipped does not reach 60 px by it.
- The log line says when a drag was judged at the lift. A diagonal drag is logged at the lift, since it is no longer final before.
- `touch-guards` says that a slide along a switch toggles nothing, and the simulator test checks it.
- The simulator console's `swipe` can lift the finger on its last move, and `scripts/mode_swipe_simtest.py` pins what flicks do.
- FORK.md states the read gap to expect.

Runs on the display only. `PROTOCOL_VERSION` does not change.

Upstream candidate: no.

## Capabilities

### New Capabilities

None.

### Modified Capabilities
- `mode-swipe`: a slanting drag is judged until it has a direction; a drag that lifts while moving is judged where it was heading.
- `touch-guards`: a slide along a switch is a travelled press and toggles nothing.

## Impact

- `src/display/core/Swipe.h`, `src/display/core/TouchGuard.h`, `src/display/ui/default/ModeSwipe.{h,cpp}`, `test/test_swipe/`, `test/test_touch_guard/`.
- Simulator: `swipe` takes a rest before the lift; `touch` reports `atLift`; `scripts/mode_swipe_simtest.py`, `scripts/touch_guards_simtest.py`.
- FORK.md.
