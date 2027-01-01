## Why

Changing mode on the touch screen takes two steps: swipe up for the menu, then tap an icon. The owner: "I don't like swipe up + tap to change modes. can we swipe between brew/steam/water and hide grind without a bluetooth grinder connected?"

- `action_on_screen_swipe` handles a swipe up on every screen and left or right only on the profile screen. Left and right do nothing on the brew, steam, water and grind screens.
- The menu already leaves Grind out when no grinder is configured (`grindAvailable` in `DefaultUI`). The owner sees Grind because "Alt Relay / SSR2 Function" defaults to Grind; the firmware has no Bluetooth grinder. Setting it to None in the web UI hides Grind today. That default is not changed here.

## What Changes

- On the brew, steam, water and grind screens, a swipe left shows the next mode and a swipe right the previous one, in the menu's order (brew, steam, water, grind), wrapping round.
- The swipe offers exactly the modes the menu offers: no Grind when the menu hides it, no Water on a dual-boiler machine.
- The swipe changes mode through the same functions as the menu's icons, so it does what the tap does.
- A swipe does nothing while a brew, steam, water or grind process runs, or while the brew screen asks for confirmation of a warning.
- Swipe up for the menu, and left and right on the profile screen, stay as they are.

Runs on the display only. `PROTOCOL_VERSION` does not change. No controller code changes.

Out of scope:

- The default of "Alt Relay / SSR2 Function", and any rule tying Grind to a connected grinder.
- A setting to turn the swipe off, page dots or any other hint on the screens, and a slide animation.
- Left and right on the status (shot), standby, menu and info screens.
- Making a swipe into steam mode harder than the tap. On a single-boiler machine either one starts heating to the steam target (see design, Risks).

Upstream candidate: yes, as one small commit after the refactor. Not sent from here.

## Capabilities

### New Capabilities
- `mode-swipe`: which mode a left or right swipe on a mode screen leads to, and when a swipe is ignored.

### Modified Capabilities

None.

## Impact

- New: `src/display/core/ModeMenu.h` (the modes offered and their order, no Arduino types), `src/display/ui/default/ModeSwipe.{h,cpp}` (applies it to a swipe), `test/test_mode_menu/`, `scripts/mode_swipe_simtest.py`.
- Edited upstream files: `src/display/ui/default/eez/actions.cpp` (hand-written, one branch in `action_on_screen_swipe`), `src/display/ui/default/DefaultUI.h` and `.cpp`, the simulator (`sim/SimConsole.cpp`, `sim/README.md`), `platformio.ini` (the native suite's line in the comment). See design.
