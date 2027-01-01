## Context

Two independent design opinions and a synthesis were taken for this change together with `swipe-anywhere` (kept with the worker's evidence: `design-brief.md`, `opinion-a.md`, `opinion-b.md`, `design-synthesis.md`, question 2). This follows the synthesis except where it says otherwise.

Upstream: `WarningLevel { IGNORE = 0, WARN = 1, ERROR = 2 }`; `WarningManager::isWarn` and `isError` test the level for equality; the touch screen's generated warning row shows an icon amber for warn and red for error; `Controller::activate` asks for confirmation when `hasError()`. The fork's reminder rode on that: level error "only because that asks", and the steam switch's icon because the row has none for it.

## Decisions

**A pure rule.** `warning_policy::treat(kind, level, active)` returns `{tone, asks}`: hidden unless active and the level is 1 or 2; `asks` when the level is 2; the tone is Reminder for a reminder, else Error at 2 and Warn at 1. It tests for equality, as upstream does, so a level outside 0 to 2 hides. The level numbers are its own constants, tied to `WarningLevel` by a `static_assert` in `WarningManager.cpp`, because that enum is in `Settings.h`, which the host tests cannot include.

**Kind is a property of the warning, not of its setting.** `WarningInfo` in `WarningManager.cpp` gains `kind`, defaulting to Condition so upstream's rows are untouched. A setting that let the owner turn any warning into a reminder was considered and dropped: whether the machine can check the thing is a fact about the warning.

**`WarningManager` answers in the rule's words.** `treatment(type)`, `isShown(type)` and `asksBeforeBrew()`. `isWarn` and `isError` become tone checks, so the generated row, which knows only those two, draws nothing for a reminder. `hasError()` keeps its meaning (an error tone is up); the brew start asks `asksBeforeBrew()`.

**The stored integer does not change.** 0 off, 1 shown, 2 shown and asks: the same three numbers, and the default stays 2. No migration, no new key, and a settings backup from before still loads. Only the words for a reminder's levels change, in the web UI.

**The wire does not change.** The web UI gets `{k, l, a}` as before and holds the kind in its own table beside the label and the icon it already holds for each key, with the tone rule in `warningTone.js`. That is the rule twice (see "Known duplication").

**The touch screen's icon is built in code.** `WarningRowIcons.cpp` adds an image to each generated warning row (the brew page's and the menu's) as its last child, found through the row's own first icon (`objects.obj0__steam_switch_on`, `objects.obj1__steam_switch_on`), so the row's flex layout places it. One table says which warnings get one; the tone gives the colour (reminder: the text colour; warn and error as the row's own icons). It is rebuilt if the screen is. The image is made by `scripts/svg_icons.py` from the SVG the web UI already uses for the reminder, at the size of the row's own icons, which the script reads from one of them (`ui_image_light_switch_off_20x20.c`), so that no number from a generated file is written down again.

**The web confirm dialog groups by kind.** Reminders under "Check these first:", conditions under upstream's "The following warnings are currently active:", each group only when it has rows. The title is upstream's "Start brew anyway?" and the button its red "Start anyway" when an error is listed; otherwise "Before you brew" and a primary "Start brew". The synthesis had one list with a changed heading only when no error was listed, which would still have put the reminder under "warnings" beside an error; the two groups are this document's.

**The settings control.** The reminder's three buttons read Off, Show and Ask first, with neutral classes, under a "Reminders" heading with one sentence of its own. Upstream's sentence about warnings and errors stays as it is.

## Known duplication

The firmware and the web UI each hold the per-warning table (key, label, and now kind) and the tone rule. Upstream already holds key and label twice. Sending the tone in the status message would not remove the web UI's copy: the native app and an older firmware still need it. Tests on both sides pin the same table.

## Upstream files edited

- `src/display/core/WarningManager.{h,cpp}`: a member on `WarningInfo`, three methods, `isWarn` and `isError` through the rule.
- `src/display/core/Controller.cpp`: `hasError()` becomes `asksBeforeBrew()` in `activate`.
- `src/display/plugins/WebSocketHandler.cpp`: `!isWarn && !isError` becomes `!isShown`.
- `src/display/ui/default/DefaultUI.cpp`: two lines return to upstream's text; two fork lines use `isShown`; one call added.
- Web: `warnings.js`, `BrewConfirmModal.jsx`, `ActionCard.jsx`, `GeneralTab.jsx`.

## Risks

- A reminder at level 2 that is not red could be overlooked on the brew screen. It still stops the next brew at the confirm step, which is what the owner asked for.
- The new web strings are English in all eight catalogs until translated.
