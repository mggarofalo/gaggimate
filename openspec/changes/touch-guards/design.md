## Context

LVGL 8.4's pointer handling (`lv_indev.c`): on release it sends `RELEASED` to the pressed object, then `SHORT_CLICKED` and `CLICKED`, checking between each whether the input device was reset. Every event an input device sends first goes to the device driver's `feedback_cb` (`lv_event.c`), which no driver in this firmware or the simulator uses. A gesture is sent once the finger has moved 50 px; `lv_indev_wait_release` drops the rest of a press.

The generated screens bind the commanding controls to functions in the hand-written `eez/actions.cpp`.

## Decisions

**The travel limit is one hook for every widget, not a flag per button.** `TouchGuards.cpp` sets `feedback_cb` on the pointer device. It notes where each press lands, follows the finger, and on `RELEASED` resets the input device if the finger was ever more than 14 px away, which is LVGL's own way to end a press without a click. This replaces two of the synthesis's three parts (press-lock off on chosen buttons, wait for release on every gesture direction) with the third, which covers both: a drag of any length in any direction on any widget is not a tap. Nothing generated is touched and no list of buttons has to be kept.

The limit applies to every tap, not only to commanding controls. A tap that slides 1.5 mm is not a tap on plus or on a menu icon either, and one rule is easier to hold in the head than two.

**The settle time is asked by the actions.** Seven functions in `actions.cpp` start with `if (!touch_guards::settled()) return;`. The alternative, recognising the controls by their generated objects inside the hook, would tie the guard to object names that a regenerated UI changes. The functions are the controls' meaning: wake, start, flush, toggle, grind toggle, standby, start anyway.

**"Appeared" is watched by a timer.** A 50 ms LVGL timer notes when the active screen changes and when the brew confirmation comes up. The brew page's adjust view is not counted: it holds no commanding control.

**Swipes are exempt from the settle time** because it is asked only by tap actions. Otherwise water to brew to steam in two quick swipes would lose the second.

**Numbers.** 14 px (about 1.5 mm on this panel) and 700 ms are the synthesis's; 700 ms is also the flush prompt's arming time in another open change. Both are constants in `TouchGuard.h`, to be confirmed on the panel.

## Upstream files edited

- `src/display/ui/default/eez/actions.cpp`: one line at the top of `action_on_wakeup`, `action_on_brew_start`, `action_on_flush`, `action_on_simple_process_toggle`, `action_on_grind_toggle`, `action_on_standby` and `action_on_warning_ignore`, and one include.
- `src/display/ui/default/DefaultUI.cpp`: `touch_guards::install()` once the first screen exists.
- `platformio.ini`: the new suite's line in the comment above `[env:native]`.

## Risks

- **A real tap refused.** If the panel's touch controller reports a resting finger as wandering more than 14 px, taps fail everywhere. The simulator cannot show this; it is the first thing to try on the panel, and the fix is the one constant.
- **0.7 s feels slow** after wake when the owner wants to start at once. Also for the panel.
- **A driver that sets `feedback_cb` later** (upstream adding a click sound, say) would be overwritten by the fork's hook; `install()` leaves a non-null callback alone and logs it, so the travel limit would then be off, not the driver's feature.
- **The hold on start** still pumps after a drag, until the flush change.
