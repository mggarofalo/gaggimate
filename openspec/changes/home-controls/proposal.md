## Why

With the mode screens as pages (`mode-swipe`), three things are still out of reach or out of sight on them:

- Standby is two steps away (swipe up, tap power), and it is now the way to stop heating. The owner: "brew/steam/water can always heat by default; standby is the heater-off mode."
- Nothing on a page says there are other pages, or where an end is.
- The owner asked for the controls in one place: "dedicated standby button would be nice too. like profile/settings/standby buttons stacked on the right side."

Two designers and a synthesis (`gm-home-ux-synthesis`) drew this; the owner: "other than that, looks great."

## What Changes

- A standby button on the right of every mode page (brew, steam, water, grind), in the same place on each. A tap does what the menu's power icon does.
- On the brew page, a profile button and an adjust button above it, following the rim: profile, adjust, standby from top to bottom. They do what the two icons beside the profile name do today, and those two icons are hidden.
- Page dots under the title: one per page the swipe offers, the shown page's lit. They are dim while a swipe would be ignored.
- While something runs on a page, profile and adjust are dimmed and do nothing; standby stays live.
- None of it shows in the brew page's adjust view, or while the brew page asks for confirmation of a warning.

Runs on the display only. `PROTOCOL_VERSION` does not change. No controller code changes. No generated EEZ file changes: the controls are built in code over the generated screens.

Out of scope, each its own change:

- The Flush button on the left of the brew page. Its place and its looks are in the model here so that the change which gives it something to do (the flush caution) only adds the button.
- Touch guards (travel limit, settle time, press-lock).
- What opening the menu does.
- A confirmation on standby. It is one tap away from being undone, and a stray tap on it only stops heating.

Upstream candidate: no; it is this owner's layout.

## Capabilities

### New Capabilities
- `home-controls`: the side buttons and page dots on the mode pages, where they sit and when each is live.

### Modified Capabilities

None.

## Impact

- New: `src/display/ui/default/HomeControlsModel.h` (positions and which control is live when; no LVGL or Arduino types), `src/display/ui/default/HomeControls.{h,cpp}` (the LVGL objects), `test/test_home_controls/`, `scripts/home_controls_simtest.py`.
- Edited upstream files: `src/display/ui/default/DefaultUI.cpp` (one include, one call in `loop()`), the simulator (`sim/SimConsole.cpp`, `sim/README.md`), `platformio.ini` (the suite's line in the comment). See design.
