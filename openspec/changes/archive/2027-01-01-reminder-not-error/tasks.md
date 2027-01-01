## 1. Refactor (behaviour unchanged)

- [x] 1.1 `src/display/core/WarningPolicy.h` and `test/test_warning_policy/`; `WarningManager` answers through it with every warning a condition; the brew start asks `asksBeforeBrew()`, and the sites that tested warn-or-error ask `isShown`
- [x] 1.2 Web: `warningTone.js` holds the tone rule and the classes, with `web/test/warning-tone.test.js`; the home page and the confirm dialog use it; the level buttons take their options as a prop

## 2. The reminder

- [x] 2.1 The steam valve reminder is a reminder in both tables; on the touch screen its own icon in the warning row (`WarningRowIcons`, `warning_icons.{c,h}` from `scripts/svg_icons.py`), and the steam switch's icon for the steam switch only
- [x] 2.2 Web: text colour on the home page; the confirm dialog's two groups, title and button; Off, Show and Ask first under "Reminders" in the settings; the catalogs
- [x] 2.3 Simulator: the `ui` command reports the reminder icon; `scripts/valve_reminder_simtest.py`

## 3. Checks and bookkeeping

- [x] 3.1 FORK.md
- [x] 3.2 The checks in FORK.md under "CI"; `openspec validate reminder-not-error --strict`
