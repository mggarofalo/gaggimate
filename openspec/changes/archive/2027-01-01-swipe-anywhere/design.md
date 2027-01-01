## Context

Two independent design opinions and a synthesis were taken for this change (kept with the worker's evidence: `design-brief.md`, `opinion-a.md`, `opinion-b.md`, `design-synthesis.md`). They agreed on the source of samples, the scope and the two fixes; where they differed the synthesis decided and this document says which way. All three took from the brief that a press on bare screen is handed to the first control it crosses; the simulator then showed that no press on these screens lands on bare screen (every one lands on a press-locked container), so the "fix" for travel measured from the crossing point has no case today. The design stands without it: the driver's samples are still the only place that says when the finger landed and lifted.

`TouchGuards.cpp` today sets the touch driver's `feedback_cb`, which LVGL calls with the code of every event it sends while it processes the touch screen. It lands its `Press` on PRESSED, moves it on PRESSING, and on RELEASED after travel calls `lv_indev_reset`, which makes LVGL skip the click.

## Decisions

**Samples come from a wrapper round the driver's `read_cb`.** `install()` keeps the driver's read function and puts its own in its place; that calls the original and hands point, state and `lv_tick_get()` to the press. The finger landed on the read where the state goes from released to pressed. `feedback_cb` cannot say that: it sees PRESSED every time LVGL hands the press to another object, and nothing after `lv_indev_wait_release`. Both the panel's read (`LV_Helper.cpp`) and the simulator's fill point and state there, and no rotation is configured, so the points are screen points. LVGL sets the active device before it calls `read_cb` and checks `wait_until_release` first thing when it processes the sample (`lv_indev.c:83`, `:821`, `:951`), so what the wrapper decides applies to the sample that caused it.

**One press, one record, three kinds.** `touch_guard::Press` is fed every sample and knows where the finger landed, how far it got, and what the press became, whichever came first: still a tap; a hold (the long-press time passed inside the 14 px circle); or a drag (it left the circle before that). The long-press time is the driver's own (`long_press_time`, 400 ms), passed in, not repeated.

**The rule is `swipe::judge(dx, dy)`, decided during the press.** Pending until the finger is 60 px from the landing point on its larger axis; then, once and for good, left or right if it is at least twice as far sideways as up or down, up or down for the reverse, else diagonal. No speed and no duration: the misses come from LVGL starting its sum again, not from its 50 px. During the press, not at lift, because the page should turn under the finger as the menu opens under it, and a verdict at lift at 72 px (one opinion) would have done nothing for the measured 70 px drag. 60 px is 6.6 mm of the 53 mm glass: slips stay under 3 mm, a meant swipe covers 15 mm or more. 2:1 is within 27° of level; LVGL takes "up" at 1:1, so between 27° and 45° neither rule changes mode and a sloppy swipe up cannot start steam heating.

**A hold is never a swipe.** Otherwise holding start would open the flush caution and the slide that follows would also change page.

**What the wrapper does with the press:**

1. While the press is a drag, it calls `lv_indev_reset_long_press` on every read, so LVGL's long-press time never passes. LVGL's gesture and scroll code read none of the three fields that sets.
2. When the drag gets its verdict, or lifts without one, it hands the press to `dragJudged` in `ModeSwipe.cpp`, which owns what a drag means and the log line. On left or right that asks `modeSwipe(step)`, unless LVGL scrolls something with this press. On a mode page it then calls `lv_indev_wait_release`, whether the page changed or not: LVGL sends nothing more to the control under the finger and PRESS_LOST at lift.
3. Up, down and diagonal are logged and left to LVGL.
4. At lift after travel it calls `lv_indev_wait_release`, so LVGL sends PRESS_LOST where it would have sent RELEASED and the click. This replaces the reset at RELEASED, and the `feedback_cb` hook goes: one hook, and a scrolled object keeps its throw. Taps never reached the old reset, so "tapping feels fine" does not depend on it. The outcome for a drag is the same on every screen the fork has: no click.

**No check for LVGL's own swipe up.** The synthesis had the wrapper stand down when LVGL had already sent its gesture up for the same press, in case the menu was opening. It cannot happen: the wrapper sees a sample before LVGL does, so on the same sample the page swipe is first and LVGL then gets nothing; and the menu's screen change is applied by `DefaultUI::loop` before it next lets LVGL read, so on any later sample the screen is no longer a mode page and the rule says so. The check would have needed a second hook or a stale field, for no case.

**`modeSwipe` is called during the read.** The mode actions ignore their event argument, set the mode at once and leave the screen change to the UI loop, in the task that runs LVGL, as the gesture handler did. `lv_async_call` would add an allocation that can fail; a made-up LVGL gesture event would mean writing LVGL's private `gesture_dir`.

**Only one of the two recognisers can change page.** The fork's `else` branch in `action_on_screen_swipe` is deleted, so LVGL's left and right on a mode page lead nowhere.

**Stage 1 only.** See the proposal's known gap. Turning LVGL's recogniser off for everything (or loosening it with `gesture_min_velocity = 0` and a press lock on the screens) would change swipe up untried, and gives no rule of dominance and no reasons to log.

**Refusals are one pure rule.** `mode_menu::swipeOutcome` answers what a swipe does and why not (not a mode page, something runs, a question is up, no page further, moved to which mode), so every refusal can be named in the log and tested on the host. `modeSwipe(step)` applies it and returns it.

**Log lines** are `ESP_LOGI`, tag `Swipe`, one per press that travelled beyond a tap: at the verdict for a swipe, at lift for the rest, each with the displacement, the duration, the number of samples and the longest gap between two. What to look for on the panel is in FORK.md.

## Upstream files edited

- `src/display/ui/default/eez/actions.cpp`: the fork's `else` branch at the end of `action_on_screen_swipe` and its include are removed. The function is upstream's text again.

## Risks

Nothing here can be tried on the panel. What differs there is only the stream of samples, which can only change what a drag is taken for:

- **A read that comes late** (the UI task redraws the whole screen every 2.5 s when idle) hides the start of a drag: the press then lands, as far as anything can tell, where the finger is at the next read. A quick swipe in that window can be read as short, or as a tap where it ends. Each line gives the longest gap between samples; a gap of 30 to 58 ms is the panel's read rate at work; gaps far over that mean the UI task was held up.
- **Contact lost mid-swipe** splits one drag into two short ones: two "short" lines within a tenth of a second.
- **A brisk flick seen in one or two samples**: "short" with a sample count of 1 or 2. The read rate is then the lever, not the rule (see `swipe-arc-and-flick` for what a flick that lifts as it moves now does).
- **A thumb's arc steeper than 2:1**: "diagonal" lines with dx between one and two times dy.
- **A hesitation before a swipe** is a hold: "held first".
- **Touch noise over 14 px on a tap**: a tap that did nothing and a "short" line with small dx and dy. This is the existing travel limit, unchanged.
- **A regenerated EEZ UI with a control that handles RELEASED** would not get it after a drag (it gets PRESS_LOST). None does today.
