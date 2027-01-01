## Context

`action_on_menu_click` is called by the swipe up on seven screens, by the chevron at the bottom of the dial screens and by the info screen's menu icon. It calls `controller.deactivate()`, `controller.setMode(MODE_BREW)` and then shows the menu. `deactivate()` does nothing when no process is active, so with nothing running the only side effect is the change to brew mode.

## Decisions

**One rule: `mode_menu::menuOpenResets(fromShotOrStandby, active)`.** It is true when a process is active, or the menu is opened from the status or the standby screen. Only then are the two calls made.

- *Active anywhere:* as upstream. A gesture that stops a pump today keeps stopping it; and a process left running under the menu would have no stop control on screen.
- *Status screen:* as upstream in every case, including a shot that has finished and is still shown. That screen belongs to another open change (#18), and the orchestrator asked that it be left alone.
- *Standby screen:* as upstream. There, opening the menu is one of the ways the display wakes into brew mode; leaving the machine in standby under a menu of modes would be a new state.
- *Everywhere else with nothing running:* only the menu is shown.

The split is clean in the code: one condition in one function. It is less clean for the owner in one case, the finished shot: a swipe up on the status screen after a shot still sets brew mode, which is the mode it is already in.

**The menu's icons are unchanged.** Each still shows its screen and sets its mode, so tapping the icon of the mode the machine is already in sets that mode again. `Controller::setMode` raises its mode-change event with the same value; the Boiler Refill plugin acts only on a change away from steam, and the simulator test checks that nothing starts.

## Upstream files edited

- `src/display/ui/default/eez/actions.cpp`: the condition in `action_on_menu_click`.

## Risks

- **The machine keeps heating under the menu.** In steam mode it stays at the steam target while the menu is up, until the owner picks a mode or standby, or the standby timeout runs out. That is the point of the change, and the menu's power icon is on it.
- **Plugins that relied on the menu forcing brew mode.** None found: the mode-change listeners act on the mode, not on the menu.
