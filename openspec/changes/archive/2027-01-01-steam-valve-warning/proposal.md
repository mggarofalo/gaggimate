## Why

The owner: "I keep forgetting to check the steam valve before brewing; can we add a step before brewing that warns me to close the steam valve?"

On a single-boiler machine (the owner's is a Gaggia Classic Pro) the steam valve is opened by hand to steam, to draw hot water from the wand, and to refill the boiler after steaming. Nothing senses it. A shot started with the valve open sends the water out of the wand instead of through the coffee.

The display already has pre-brew warnings (`WarningManager`): each has a level from settings (ignore, warn, error), an icon on the brew screen, and, at error level, a confirm step before a brew starts, on the touch screen and in the web UI. "Steam switch is on" is the electrical switch, not the valve.

## What Changes

- One more warning of the existing kind, key `steamValve`, label "Close the steam valve", with its own level in settings.
- It is active when the valve may be open: the machine has entered steam mode, or run the pump in water mode, since the last start from brew mode went ahead. Merely entering water mode does not count: with the modes as pages to swipe between, passing over the water page would arm it. A start from brew mode that goes ahead (with the confirm step answered, or without one) clears it. A flush does not.
- Its level defaults to error, so the confirm step appears. The orchestrator's brief asked for warn; at warn level upstream shows only an icon on the brew screen and starts the brew without a step, which is not what the owner asked for.
- The touch screen shows it with the steam switch's icon (the generated screens have a fixed set of icons; see design). The web UI lists it with the other warnings in Settings, on the dashboard and in its confirm dialog.

Runs on the display only. `PROTOCOL_VERSION` does not change. No controller code changes.

Out of scope:

- Sensing the valve, or detecting an open valve from pressure during the first seconds of a shot (see design).
- Dual-boiler machines: they never enter steam or water mode, so the warning is never active there.
- Remembering the reminder across a restart of the display.
- A new screen, or a new icon in the generated UI.

Upstream candidate: possibly; the rule is small and the warning list is upstream's. Not sent from here.

## Capabilities

### New Capabilities
- `steam-valve-reminder`: when the display reminds the owner to close the steam valve before a brew, and when it stops.

### Modified Capabilities

None.

## Impact

- New: `src/display/core/SteamValveReminder.h` (the rule, no Arduino types), `test/test_steam_valve_reminder/`, `web/src/assets/warnings/steam-valve.svg`.
- Edited upstream files: `src/display/core/WarningManager.h` and `.cpp`, `Settings.h` and `.cpp`, `Controller.h` and `.cpp`, `src/display/plugins/WebUIPlugin.cpp`, `src/display/ui/default/DefaultUI.cpp`, `web/src/utils/warnings.js`, the eight `web/src/locales/*/messages.po`, `platformio.ini` (the suite's line in the comment). See design.
