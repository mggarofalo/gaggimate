## Why

The owner, after first use of the valve reminder on the panel: "what's the red rectangle icon with a small square in the bottom half?", and then: "on the red icon, I don't like that I get an error until it's proved not an error".

The red icon is the steam switch's warning icon (a light switch). The steam valve reminder lights it, because the generated warning row has no icon for the reminder, and it is red because the reminder's level is error, which it is only because upstream asks before a brew for error-level warnings alone. So upstream ties two things together that the reminder needs apart: **asking before the brew starts** and **being drawn as a fault**. Nothing senses the valve, so nothing can ever prove it closed; after every steam session a red fault sits on the brew screen until the next shot.

## What Changes

- **Refactor first:** one pure rule, `warning_policy::treat` in `src/display/core/WarningPolicy.h`, says how a warning is treated: its tone (hidden, reminder, warn, error) and whether a brew asks first. `WarningManager`, the brew start, the status message and the touch screen go through it. With every warning a condition, as today, nothing changes.
- A warning has a **kind**: a condition (something is wrong, or due) or a reminder (something to do before the brew that the machine cannot check). The steam valve reminder is the one reminder.
- A reminder is never drawn as a fault. On the touch screen it has **its own icon** (the tap the web UI already shows for it), in the text colour, in the warning row, and the steam switch's icon lights for the steam switch only. In the web UI it is in the text colour on the home page and in the confirm dialog.
- It **still asks before the brew** at its default. The web UI's confirm dialog lists reminders under "Check these first:", apart from "The following warnings are currently active:", and when no error is listed its title is "Before you brew" and its button "Start brew", not "Start brew anyway?" and a red "Start anyway". The touch screen's dialog says "Confirm" and lists the labels, as before: it has no wording of a fault.
- **The setting keeps its stored values.** `warnSteamValve` stays an integer 0, 1 or 2 and stays 2 by default; nothing is migrated. For a reminder the web UI's three buttons read Off, Show and Ask first, under a "Reminders" heading below the warnings, in neutral colours.
- Every other warning looks and acts exactly as before.

Runs on the display only. `PROTOCOL_VERSION` does not change. The status message's `{k, l, a}` does not change.

Upstream candidate: no. Upstream has no such reminder; the split of "asks" from "error" would be worth offering once it has proved itself here.

## Capabilities

### New Capabilities

None.

### Modified Capabilities
- `steam-valve-reminder`: the reminder is a reminder, not an error: its own icon and a neutral colour, off, show or ask first as its levels, and its own place in the confirm dialog.

## Impact

- New `src/display/core/WarningPolicy.h` and `test/test_warning_policy/`; `src/display/core/WarningManager.{h,cpp}` (upstream's; a kind for each warning, the treatment, `isShown`, `asksBeforeBrew`), one line each in `Controller.cpp` and `WebSocketHandler.cpp`, `Settings.h` (a comment).
- New `src/display/ui/default/WarningRowIcons.{h,cpp}` (icons the generated warning row has none for, built in code as children of the row) and `warning_icons.{c,h}` (made by `scripts/svg_icons.py` from `web/src/assets/warnings/steam-valve.svg`, at the size of the row's own icons). `DefaultUI.cpp`: the two lines that lit the steam switch's icon are upstream's again; one call added.
- Web: new `web/src/utils/warningTone.js` and `web/test/warning-tone.test.js`; `warnings.js`, `BrewConfirmModal.jsx`, `ActionCard.jsx`, `GeneralTab.jsx`; the eight `messages.po` catalogs.
- Simulator: the `ui` console command reports the reminder icon; `scripts/valve_reminder_simtest.py`.
