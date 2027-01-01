## Why

`swipe-arc-and-flick` judges a drag that lifts while moving at the point it was heading for. Nothing has run on the panel, and the panel's log is the only way to check that rule there. Two independent design opinions and their synthesis (`flick-design-synthesis.md` in the worker's evidence) found that the log line cannot show it:

- The carry is worked out from the drag's last step and the time to the read that found the finger up. The line gives neither, so a swipe judged at the lift, or a flick that still missed, cannot be recomputed from the log.
- The touch driver reports "no finger" on an I2C error or a bad status as well as on a lift (`TouchClassCST816::getPoint`). A point dropped in the middle of a drag looks like a lift, and since `swipe-arc-and-flick` a fragment seen 30 to 59 px out and still moving changes the page at once, with the rest of the stroke landing as a new press on the new page. Whether the panel drops points is not known. The sign is a press that lands within one read of the last lift, which today has to be inferred from two lines' timestamps and is not seen at all when the second fragment is a tap's length.

## What Changes

- The `Swipe` log line also gives the last step (pixels along x and y, and milliseconds), the time from the last sample to the read that found the finger up when the line is written at the lift, and the time from the previous press's lift to this one's landing.
- The simulator's `touch` reports the same numbers.
- No rule changes: what is a swipe stays as `swipe-arc-and-flick` left it.

Not in this change, by the synthesis: reading the touch screen on every pass. LVGL counts its gesture minimum and its scroll throw decay per read (`lv_indev.c`, `lv_indev_scroll.c`), so reading twice as often doubles the speed the swipe up for the menu needs and halves how far lists coast. That waits for the panel's log (the longest gap per drag says whether it would help) and a change of its own.

Runs on the display only. `PROTOCOL_VERSION` does not change.

Upstream candidate: no.

## Capabilities

### New Capabilities

None.

### Modified Capabilities
- `mode-swipe`: the log line shows what a judgement at the lift was made from, and how soon a press followed the last lift.

## Impact

- `src/display/core/TouchGuard.h`, `src/display/ui/default/ModeSwipe.{h,cpp}`, `test/test_touch_guard/`.
- Simulator: `touch` (`sim/SimConsole.cpp`, `sim/README.md`), `scripts/mode_swipe_simtest.py`.
- FORK.md.
