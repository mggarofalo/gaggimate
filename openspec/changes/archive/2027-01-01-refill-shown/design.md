## Context

- `BoilerFillPlugin` listens to `controller:mode:change`, which `Controller::setMode` raises before it assigns the new mode. When the old mode is steam and the new one is neither steam nor standby, it calls `startProcess(new PumpProcess(steamFillTime))`. `startProcessLocked` refuses while another process is active.
- `PumpProcess` is also what water mode runs. Its type is `MODE_WATER`; nothing tells the two uses apart.
- `DefaultUI` follows `controller:mode:change` with the screen for the mode.
- Every way into standby ends in `Controller::activateStandby()` or `setMode(MODE_STANDBY)`.

## Decisions

**Mark the run with a subclass: `RefillProcess : PumpProcess`, and one virtual, `Process::isRefill()`, false by default.** The firmware is built without RTTI, and `SetupWizardPlugin` has another process of type `MODE_WATER`, so a cast from the type is not safe. `Controller::isRefilling()` asks the current process. Both of the plugin's runs (start-up fill and after steam) are refills.

**A new `Controller::requestStandby()` for standby that someone asks for; `activateStandby()` stays immediate.** The alternative was to make `activateStandby()` wait and give the firmware's own callers a new immediate one. Immediate is the safe meaning (heater off now), so it keeps the existing name and the existing callers that need it: the error and lost-link paths, the update, autotune, the setup wizard and start-up. Five callers move to the new one: the touch screen's power button, the standby timeout, the web UI's mode switch, HomeKit and the auto-wakeup switch-off.

`requestStandby()`:

1. In steam mode on a machine that refills on leaving steam (single boiler, plugin on, a time above 0): stop the steam process and set brew mode. The plugin starts the refill as it does for any exit to brew.
2. If a refill is now running: remember that standby is wanted, and return.
3. Otherwise `activateStandby()`.

The loop calls `activateStandby()` once the refill has ended, however it ended (its time ran out, or the owner stopped it).

Brew mode for the few seconds of the refill is the existing path, not a new state: the heater aims at brew temperature, which is below where the boiler is, and the display shows the brew screen, where the notice is.

**The wish is dropped by any request for a mode, changed or not** (corrected after review: the first version dropped it only when the mode changed, and during the wait the mode is already brew, so asking for brew did not cancel it, and from the web UI asking for brew stopped the refill and so brought the standby on). `setMode` clears it on every call. `requestStandby` sets it after its own `setMode(MODE_BREW)`. Opening the menu is not such a request. After the menu learned to keep the mode (`menu-open`), it still asked for brew mode while a process ran, and a refill counted as one, so the menu cancelled the wait (second review). `action_on_menu_click` now leaves a refill out of "a process runs": over a refill the menu only opens.

**A grind start during a refill is refused before it is announced** (after review). The refill now survives into grind mode, where `activateGrind()` raised `controller:grind:start` and `startProcess` then refused: nothing ground, and a Smart Grind plug was switched on with no end event to switch it off.

**The rule is `StandbyAfterRefill.h`:** whether standby leaves steam first, and the latch (`request`, `cancel`, `due`). Natively tested. `Controller` holds one.

**Water and grind: stop the process, then change the mode** (two lines swapped in each of `action_on_water_screen` and `action_on_grind_screen`), as `action_on_brew_screen` already does. The refill then starts on the mode change and nothing stops it.

**The entries to a mode do not stop a refill: `Controller::stopForModeChange()`.** Found while testing, and not in the design's list: on today's screens every way out of steam goes through the menu. `action_on_menu_click` leaves steam for brew mode, which starts the refill behind the menu, and the entry tapped next (`action_on_brew_screen` and the others) called `deactivate()`, which ended it. So the refill after steam ran only for as long as the owner looked at the menu. The menu, brew, water and grind entries now stop the process of the mode being left, but not a refill. Entering steam mode again still ends it. The water page names it too (added after review, once the menu kept the mode and so made steam to water a direct move): `refill_notice::update` takes the screen, and `DefaultUI` calls it for the brew and the water screen. The water page's bottom button is upstream's toggle, stop while any pump run is active, so the first tap during a refill stops the pump and starts no water, and the second starts hot water. That is kept and specified rather than changed: the button shows stop, a pump the owner did not start should stop on the first tap, and hot water itself pumps fresh water into the boiler, so a refill cut short there costs nothing.

**The notice is built in code over the brew screen** (`RefillNotice.cpp`), like the fork's other additions, because the brew screen is generated. It covers the profile name and its two buttons, so they cannot be tapped while the pump runs. The brew screen has no stop for it: the start button does nothing while any process runs (`Controller::activate`), as upstream, and the refill is 5 s by default. Lines: "Refilling boiler", "Keep the steam valve closed", and "Standby follows" while standby waits. No countdown: the time is 5 s by default and slice 6 replaces the timer.

The idle-screen change (`HomeControls`, another branch) redraws the brew page and may replace the notice with its own view; it needs only `Controller::isRefilling()` and `isStandbyAfterRefill()`.

## Upstream files edited

- `src/display/core/process/Process.h`: one virtual with a default.
- `src/display/plugins/BoilerFillPlugin.cpp`: the two `new PumpProcess` become `new RefillProcess`.
- `src/display/core/Controller.h`, `.cpp`: `requestStandby`, `isRefilling`, `isStandbyAfterRefill`, the member; one line in `setMode`, one in `loop` (the timeout's call) and the check beside it.
- `src/display/ui/default/eez/actions.cpp`: `action_on_standby` calls `requestStandby` and shows the brew screen while standby waits; the menu, brew, water and grind entries call `stopForModeChange()` where they called `deactivate()`, and water and grind do so before the mode changes. The file is hand-written; EEZ Studio generates `actions.h`.
- `src/display/plugins/WebSocketHandler.cpp` (`req:change-mode` to standby), `HomekitPlugin.cpp`, `AutoWakeupPlugin.cpp`: one call each.
- `src/display/ui/default/DefaultUI.cpp`: one call in `updateWarnings()`'s neighbour, the per-frame update.
- `sim/SimConsole.cpp`, `sim/README.md`: `ui` reports the mode, the refill and the wait; `standby request`.
- `platformio.ini`: the suite's line in the comment.

## Risks

- For the length of the refill (5 s by default) after a standby request the heater is on at brew temperature and the pump runs. A request made to stop everything now would be late by that much. The firmware's own emergency paths do not go through it. The touch screen cannot stop a refill except by entering steam mode again; the hardware brew switch and the web UI's stop can. The refill's time is held to 30 s (`RefillTime.h`), because the web UI stores whatever is typed and a negative time became a run of about 49 days in `PumpProcess`'s unsigned compare; upstream's menu used to end such a run and no longer does.
- A refill with the steam valve open sends water out of the wand. That is upstream's behaviour on every exit from steam to brew; this change adds the exits to standby, and the line on the screen.
- The mode-swipe change also edits `actions.cpp`. The two swaps conflict textually with a rewrite of those actions; the rule to keep is "stop the process before the mode changes".
- `standbyAfterRefill` is a plain flag written from the UI and web tasks and read in the loop, like `flushPending` beside it.
