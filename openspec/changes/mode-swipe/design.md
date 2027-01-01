## Context

`action_on_screen_swipe` in `src/display/ui/default/eez/actions.cpp` receives LVGL's gesture event from seven generated screens. That file is hand-written: EEZ Studio generates `actions.h`, `screens.c`, `eez-flow.cpp` and the rest of the folder, and upstream edits `actions.cpp` by hand to implement the declared actions.

The menu's icons call `action_on_brew_screen`, `action_on_steam_screen`, `action_on_water_screen` and `action_on_grind_screen`. Each shows its screen, sets the mode (steam does not on a dual-boiler machine) and ends any process.

Which icons the menu shows is decided twice already, both upstream: the generated flow hides Water on a dual-boiler machine and Grind when `grindAvailable` is false, and the menu effect in `DefaultUI.cpp` counts the shown icons the same way to space them. `grindAvailable` is computed in `DefaultUI::updateState` on every pass of the UI loop.

## Decisions

**One list of the modes offered, in `src/display/core/ModeMenu.h`.** `mode_menu::offered(dualBoiler, grindAvailable)` returns brew, steam, water unless dual boiler, grind when available. The menu effect takes its icon count from it (refactor, behaviour unchanged) and the swipe takes its order from it. `DefaultUI::offeredModes()` feeds it the two flags `updateState` already keeps, so the rule for Grind stays where it is. The generated flow's two hidden flags cannot be made to read the list; a test pins the list to what they do.

**The swipe follows the menu on a dual-boiler machine too.** There the menu offers brew and steam, and the steam icon shows the steam screen without changing mode. The swipe calls the same function, so it does the same. The alternative, no swipe on dual-boiler machines, would be a second rule for what the order is. This was the orchestrator's to change ("leave them out if that is what the menu does"); the menu leaves only Water out. Not tried on a dual-boiler machine: the simulator's mock is single-boiler.

**Left is next, right is previous, wrapping.** The orchestrator's choice. It matches the profile screen, where left is the next profile.

**From a screen whose mode is not offered, either direction leads to brew.** This happens when Grind is turned off in the web UI while the grind screen is up. Doing nothing there would leave the swipe dead on that screen for no visible reason.

**A swipe is ignored while a process is active or the brew confirmation is up.** The menu's functions end a running process; a swipe is too easy to make by accident to be allowed to stop a shot. `Controller::isActive()` covers brew, water, steam pump and grind. On the status screen the swipe does nothing in any case, since it is not a mode screen. The brew confirmation overlay asks a question that a swipe should not dismiss.

**The glue is a new file, `src/display/ui/default/ModeSwipe.cpp`.** It holds one table of mode, screen and menu function, and `modeSwipe(e, direction)`. `action_on_screen_swipe` gains one `else` branch that calls it. Another open change adds left and right on the status screen; it can add its own branch or be called from the same place without touching this one.

**No animation, no dots.** The screen changes as it does from the menu (`LV_SCR_LOAD_ANIM_NONE`). Each mode screen already names itself by its icon and controls, and a wrong swipe is undone by the opposite one.

## Upstream files edited

- `src/display/ui/default/eez/actions.cpp`: one `else` branch in `action_on_screen_swipe` and one include. The gesture arrives there.
- `src/display/ui/default/DefaultUI.h`: `offeredModes()` and one include. The two flags are private members of an upstream class.
- `src/display/ui/default/DefaultUI.cpp`: the menu effect's icon count comes from the list.
- `sim/SimConsole.cpp`, `sim/README.md`: `swipe X1 Y1 X2 Y2`, `modes` and `altrelay N` on the console. Without them a script cannot swipe or turn Grind off.
- `platformio.ini`: the new suite's line in the comment above `[env:native]`.

## Risks

- **Steam by accident.** On a single-boiler machine steam mode heats the boiler to the steam target (140 °C on the owner's machine) from the moment it is entered. Today that takes a swipe up and a tap on one of up to four icons. With this change one horizontal drag of 50 px (LVGL's default `gesture_limit`) on the brew screen does it, and steam is brew's left neighbour. This is materially easier to do by accident than the tap. Nothing here reduces it: the order and the absence of a confirmation are the orchestrator's choices, and the limits on what steam mode may do (`boiler-temperature-limits`, the controller's own cut-outs, the steam timeout) are unchanged. Options if it proves a nuisance: put water next to brew, or a longer drag for this gesture.
- **A drag that starts on a button.** LVGL sends the gesture to the screen and the swipe handler makes the input device wait for release, so the button under the finger is not clicked as well. The same holds for swipe up today.
- **Rebase.** The one upstream function edited for behaviour is `action_on_screen_swipe`. If upstream adds its own left and right handling there, drop the fork's branch or put it after upstream's.
