## Why

The mode pages now take swipes, and standby sits 133 px from start. Two kinds of stray touch start or stop things today:

- **A drag that ends as a tap.** LVGL clicks the widget a press began on when the finger lifts, wherever it lifts (press-lock), unless the screen's swipe handler asked it to wait for release. The fork's handler asks only when a swipe changes the page. So a swipe at an end page, a swipe while something runs, any swipe down, and any drag shorter than the 50 px a swipe needs, all click whatever was under the finger: the start control, plus and minus, standby.
- **The second touch of a pair.** A tap that changes the screen puts new controls under the finger: wake lands where start is, the chevron where the menu's power icon is, standby where a wake is taken.

The synthesis (`gm-home-ux-synthesis`) lists four guards: press-lock, wait for release, a travel limit and a settle time. The owner took the design ("other than that, looks great").

## What Changes

- **Travel limit.** A press whose finger moved more than 14 px from where it landed, at any moment, ends without a click, on every widget of every screen.
- **Settle time.** For 0.7 s after a screen appears, or after the brew page's warning confirmation appears, the controls that heat, pump, sleep or wake ignore taps: wake, start, the hold on start, the water and steam toggle, the grind toggle, standby (the menu's, the dial's and the home button) and "start anyway" on the confirmation.
- Swipes are unchanged, and are not held back by the settle time.

Runs on the display only. `PROTOCOL_VERSION` does not change. No controller code changes.

Out of scope:

- A travel limit on the long press (the hold on start). LVGL sends it while the finger is down; the flush change turns that hold into opening a caution.
- The menu's mode icons, which heat on entry: a fast swipe up and tap stays possible.
- The synthesis's fourth rule (only stop and standby work while something runs); `home-controls` and `mode-swipe` already do that for what the fork added.

Upstream candidate: the travel limit, possibly. Not sent from here.

## Capabilities

### New Capabilities
- `touch-guards`: which touches count as taps, and when the commanding controls take them.

### Modified Capabilities
- `mode-swipe`: a swipe on the standby screen no longer wakes the display, because it is no longer a tap.

## Impact

- New: `src/display/core/TouchGuard.h` (the two rules, no Arduino types), `src/display/ui/default/TouchGuards.{h,cpp}` (applies them to LVGL), `test/test_touch_guard/`, checks in `scripts/home_controls_simtest.py`.
- Edited upstream files: `src/display/ui/default/eez/actions.cpp` (hand-written; one line at the top of seven actions), `src/display/ui/default/DefaultUI.cpp` (one call), `platformio.ini` (the suite's line in the comment).
