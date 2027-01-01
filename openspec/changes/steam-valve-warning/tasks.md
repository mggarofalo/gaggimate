## 1. The rule

- [x] 1.1 `src/display/core/SteamValveReminder.h`: pending after steam or water mode, cleared by a brew that goes ahead; `test/test_steam_valve_reminder/` covers the scenarios of the first two requirements

## 2. The display applies it

- [x] 2.1 `Settings`: `warnSteamValve` (`wl_valve`, default error), in the settings handler and its JSON
- [x] 2.2 `Controller` feeds the rule from `setMode` and `activate`; `WarningManager` gains the `steamValve` warning; the touch screen lights the steam switch's icon
- [x] 2.3 Simulator: stills of the confirm step with the warning, after steam mode

## 3. Web UI

- [x] 3.1 `warnings.js` lists the warning with its own icon; `npm run i18n:extract` updates the catalogues

## 4. Checks and bookkeeping

- [x] 4.1 FORK.md lists the new paths and edited upstream files; the suite is named in `platformio.ini`
- [x] 4.2 The checks in FORK.md under "CI"; `openspec validate steam-valve-warning --strict`
