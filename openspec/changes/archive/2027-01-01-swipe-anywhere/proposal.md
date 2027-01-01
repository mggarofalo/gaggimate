## Why

The owner, after first use of the page swipe on the panel: "tapping feels fine. swiping feels a little off (I don't know where the swipe area is, so I miss it and it feels like the screen is nonresponsive)".

There is no swipe area: the whole page takes a swipe. What makes it miss is how LVGL 8.4 finds a gesture, which the page swipe was built on (`indev_gesture` in `lv_indev.c`), and what else LVGL does with a press meanwhile:

- **Speed.** LVGL adds up the movement of each read and starts the sum again on any read that moved under 3 px. LVGL's read is due every 30 ms, but it runs only on a pass of the UI task, which sleeps 25 ms a pass: a read comes every 30 to 58 ms on the panel and about every 45 ms in the simulator. So a drag slower than 50 to 100 px/s is never a gesture, however far it goes (near 65 px/s in the simulator), and a drag that pauses starts over and needs 50 px more. Two reads that return the same point (a touch controller with no new sample yet) count as a pause.
- **The long press.** After 0.4 s LVGL sends a long press to the control the finger landed on, whatever the travel. A slow swipe that begins on start opens the flush caution.

Measured on the simulator before this change (brew page, swipes left, six tries each; `before-what-misses.txt` in the worker's evidence):

| Drag | Changed page |
| --- | --- |
| 70 px in 0.2 s | 6 of 6 |
| 120 px in 0.2 s | 6 of 6 |
| 120 px in 0.7 s | 6 of 6 |
| 120 px in 1.5 s | 5 of 6 |
| 120 px in 3 s | 0 of 6 |
| 100 px in 0.2 s with a 0.3 s rest halfway | 0 of 6 |
| 120 px in 0.2 s beginning on start | 6 of 6 |
| 120 px in 1.5 s or 3 s beginning on start | 0 of 12, and the flush caution opened each time |

Where the finger lands is not a cause. LVGL hands a press on a bare screen to the first control the finger crosses and starts its sum again, but on the brew, steam, water, grind and menu screens every press lands on a container that keeps it (`hit` in the simulator's console shows it). What cannot be mended by any rule is a first read that comes late, when the finger has already moved: the press then lands, as far as anything can tell, where the finger is by then. The new log line gives the longest gap between samples, which is how such stalls will show on the panel.

## What Changes

- The display watches the touch driver's own samples (a wrapper round its read function): where the finger landed, every point since, when it lifted. The travel limit of `touch-guards` is measured on that record, so it does not depend on which control LVGL holds the press on, and a dragged press is ended through LVGL's own wait-for-release.
- **Fix:** a press that left the 14 px tap circle before the long-press time raises no long press. A press that stayed in the circle that long is a hold, and is never also a swipe.
- On a mode page, a drag is a swipe left or right when the finger is first 60 px from where it landed and at least twice as far sideways as up or down. No speed, no time limit, from anywhere on the page, across anything. The control under the finger is not pressed.
- LVGL's gesture no longer changes page: the fork's branch in `action_on_screen_swipe` goes, and that function is upstream's again.
- One log line (info level, tag `Swipe`) for every press that travelled beyond a tap: displacement, duration, samples, the longest gap between samples, and what was made of it. The orchestrator asked for debug level; release builds compile debug lines out (`CORE_DEBUG_LEVEL=3`), so these are info.

Runs on the display only. `PROTOCOL_VERSION` does not change. No controller code changes.

Out of scope, and a known gap: **swipe up for the menu, and left and right on the profile and status (shot) screens, stay LVGL's gesture**, with the weaknesses above. Swipe up is the only way to the menu on the touch screen and nothing here can be tried on the panel, so it moves to the new rule in a later change, once the log lines from the panel have shown the rule on real touches: every swipe up is already logged with what the new rule would have made of it.

Upstream candidate: no (upstream has no page swipe). The travel limit is the fork's too.

## Capabilities

### New Capabilities

None.

### Modified Capabilities
- `mode-swipe`: how a swipe left or right is told, and that each is logged.
- `touch-guards`: travel is measured from where the finger landed on the glass; a drag is not a hold.

## Impact

- New `src/display/core/Swipe.h` (the rule) and `test/test_swipe/`.
- `src/display/core/TouchGuard.h` (one press, from the driver's samples), `src/display/ui/default/TouchGuards.cpp` (the wrapper; the event hook goes), `src/display/core/ModeMenu.h` (what a swipe does and why not, as one rule), `src/display/ui/default/ModeSwipe.{h,cpp}`, `test/test_touch_guard/`, `test/test_mode_menu/`.
- Simulator: `swipe` takes a duration and a pause; new `hit` and `touch` commands; `scripts/mode_swipe_simtest.py` and `scripts/touch_guards_simtest.py`.
- Edited upstream file: `src/display/ui/default/eez/actions.cpp` (hand-written), where the fork's `else` branch and include are removed.
