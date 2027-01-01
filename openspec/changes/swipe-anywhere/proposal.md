## Why

The owner, after first use of the page swipe on the panel: "tapping feels fine. swiping feels a little off (I don't know where the swipe area is, so I miss it and it feels like the screen is nonresponsive)".

There is no swipe area: the whole page takes a swipe. What makes it miss is how LVGL 8.4 finds a gesture, which the page swipe was built on (`lv_indev.c`, `indev_gesture` and `indev_proc_press`):

- It adds up the movement of each 30 ms read and starts the sum again on any read that moved under 3 px. A drag that slows or pauses starts over, and needs 50 px more.
- A screen is not press-locked, so a press that lands on bare screen is handed to the first control the finger crosses, and the sum starts again there.
- It looks for no gesture at all while it scrolls something.

On the simulator, 120 px drags at 600 px/s changed page from every start point tried, and 70 px drags failed wherever the path crossed a control's edge (evidence: `before-swipe-grid-70px.txt`).

The same hand-over breaks the travel limit of `touch-guards`: `TouchGuards.cpp` restarts its measurement when LVGL sends PRESSED to the next control, so travel is measured from the crossing, not from where the finger landed. **A 70 px drag from bare screen at (310, 360) that ends on the brew page's start control at (240, 360) started a shot on the simulator.** And a long press fires after 0.4 s on the pressed control whatever the travel, so a slow drag that begins on start opens the flush caution.

## What Changes

- The display watches the touch driver's own samples (a wrapper round its read function), so it knows where the finger landed whatever LVGL makes of the press since.
- **Fix:** the travel limit is measured from where the finger landed on the glass. A drag that ends on a control does not click it.
- **Fix:** a press that left the 14 px tap circle before the long-press time raises no long press. A press that stayed in the circle that long is a hold, and is never also a swipe.
- On a mode page, a drag is a swipe left or right when the finger is first 60 px from where it landed and at least twice as far sideways as up or down. No speed, no time limit, from anywhere on the page, across anything. The control under the finger is not pressed.
- LVGL's gesture no longer changes page: the fork's branch in `action_on_screen_swipe` goes, and that function is upstream's again.
- One log line (info level, tag `Swipe`) for every press that travelled beyond a tap: displacement, duration, samples, and what was made of it. The orchestrator asked for debug level; release builds compile debug lines out (`CORE_DEBUG_LEVEL=3`), so these are info.

Runs on the display only. `PROTOCOL_VERSION` does not change. No controller code changes.

Out of scope, and a known gap: **swipe up for the menu, and left and right on the profile and status (shot) screens, stay LVGL's gesture**, with the two weaknesses above. Swipe up is the only way to the menu on the touch screen and nothing here can be tried on the panel, so it moves to the new rule in a later change, once the log lines from the panel have shown the rule on real touches: every swipe up is already logged with what the new rule would have made of it.

Upstream candidate: no (upstream has no page swipe). The travel limit is the fork's too.

## Capabilities

### New Capabilities

None.

### Modified Capabilities
- `mode-swipe`: how a swipe left or right is told, and that each is logged.
- `touch-guards`: travel is measured from the landing point; a drag is not a hold.

## Impact

- New `src/display/core/Swipe.h` (the rule) and `test/test_swipe/`.
- `src/display/core/TouchGuard.h` (one press, from the driver's samples), `src/display/ui/default/TouchGuards.cpp` (the wrapper; the event hook goes), `src/display/core/ModeMenu.h` (what a swipe does and why not, as one rule), `src/display/ui/default/ModeSwipe.{h,cpp}`, `test/test_touch_guard/`, `test/test_mode_menu/`.
- Simulator: `swipe` takes a duration and a pause; new `touch` command; `scripts/mode_swipe_simtest.py` and `scripts/touch_guards_simtest.py`.
- Edited upstream file: `src/display/ui/default/eez/actions.cpp` (hand-written), where the fork's `else` branch and include are removed.
