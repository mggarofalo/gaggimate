## Why

Opening the menu (swipe up, or the chevron) is not only a look at the menu. `action_on_menu_click` first ends any process and puts the machine in brew mode, then shows the menu. With heating now tied to the mode ("brew/steam/water can always heat by default; standby is the heater-off mode", the owner), that means a swipe up on the steam page ends steam mode: the boiler is left to cool, and on this machine the Boiler Refill plugin runs the pump because the mode went from steam to brew. The synthesis (`gm-home-ux-synthesis`) asks that opening the menu change nothing; the orchestrator limited that to the idle pages and left the shot screen as it is.

## What Changes

- From the brew, steam, water and grind pages, and from the info and profile screens, opening the menu with nothing running only shows the menu. The mode stays.
- Unchanged: with a process active, opening the menu ends it and puts the machine in brew mode, from any screen. From the status (shot) screen and from the standby screen it does what it does upstream in every case.

Runs on the display only. `PROTOCOL_VERSION` does not change. No controller code changes.

Out of scope: what the menu does over a running shot (the status screen has its own open change), the menu's looks, and its power icon.

Upstream candidate: possibly; not sent from here.

## Capabilities

### New Capabilities
- `menu-open`: what opening the menu does besides showing it.

### Modified Capabilities

None.

## Impact

- `src/display/core/ModeMenu.h` (the rule), `test/test_mode_menu/`, `scripts/mode_swipe_simtest.py`.
- Edited upstream file: `src/display/ui/default/eez/actions.cpp` (hand-written): `action_on_menu_click` asks the rule before its two calls.
