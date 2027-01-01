## Why

The owner chose the combined idle-screen design (2027-01-01), whose fifth slice is "Refill shown and finished". The orchestrator asked for it as a change of its own.

After steaming, part of a single boiler's water has left as steam. Upstream's Boiler Refill plugin (`BoilerFillPlugin`, on for the owner's machine) runs the pump with the brew valve shut for "On steam deactivate" seconds when steam mode is left. Three things are wrong with it today, all checked in the code:

- Leaving steam for standby does not refill: the plugin skips standby by design. That covers the power button and the standby timeout in steam mode. The boiler is then reheated part empty at the next wake.
- A refill that is running is cut off by standby: `Controller::activateStandby()` sets the mode and then calls `deactivate()`. The machine's record for 2027-01-01 shows one cut after about a second.
- Leaving steam for water or grind does not refill: `action_on_water_screen` and `action_on_grind_screen` change the mode before they stop the process, so the refill is refused by `startProcessLocked` (a steam process still runs) or started and stopped at once.

And nothing on the touch screen says what the pump is doing. The brew screen shows a running process and no name for it. With the steam valve open the refill goes out of the wand instead of into the boiler.

## What Changes

- The plugin's pump runs are marked as refills, so the display can tell a refill from hot water.
- While a refill runs, the brew screen says "Refilling boiler" and "Keep the steam valve closed".
- Standby asked for in steam mode leaves steam first, so the refill runs, and goes to standby when the refill has ended. Standby asked for while a refill runs waits for it. "Asked for" is the touch screen's power button, the standby timeout, the web UI's mode switch, HomeKit and the auto-wakeup schedule's switch-off. While it waits, the brew screen adds "Standby follows".
- Choosing a mode on the touch screen no longer ends a refill. Today every way out of steam goes through the menu: opening it starts the refill, and tapping brew, water or grind ended it. Water and grind also stop the steam process before the mode changes, so a refill started by leaving steam for them directly is not refused.
- Standby that the firmware itself orders (a controller error, a lost link, an update, the start of an autotune, the setup wizard) is immediate, as before.

Runs on the display only. `PROTOCOL_VERSION` does not change. No controller code changes. No web UI change.

Out of scope:

- A refill that ends on pressure instead of time, and replacing the start-up fill (the design's slice 6, after bench measurements).
- A Refill button. The design has none.
- A mode change from the web UI while a refill runs still ends it.
- Naming the refill on the water screen, on the status screen, or in the web UI.
- Machines with the plugin off, and dual boilers: unchanged.

Upstream candidate: the two reordered lines and standby-after-refill possibly. Not sent from here.

## Capabilities

### New Capabilities
- `boiler-refill`: what the fork adds to the refill after steaming: it is named on the brew screen, and standby, water and grind no longer skip or cut it.

### Modified Capabilities

None.

## Impact

- New: `src/display/core/StandbyAfterRefill.h` (the rule, no Arduino types), `test/test_standby_after_refill/`, `src/display/core/process/RefillProcess.h`, `src/display/ui/default/RefillNotice.{h,cpp}`, `scripts/refill_simtest.py`.
- Edited upstream files: `src/display/core/process/Process.h`, `src/display/core/Controller.h` and `.cpp`, `src/display/plugins/BoilerFillPlugin.cpp`, `WebSocketHandler.cpp`, `HomekitPlugin.cpp`, `AutoWakeupPlugin.cpp`, `src/display/ui/default/eez/actions.cpp` (hand-written, despite its folder), `src/display/ui/default/DefaultUI.cpp`, the simulator's console, `platformio.ini` (the suite's line). See design.
