## Why

The Calibration tab always shows a yellow warning, "Please ensure the boiler temperature is below 50°C before starting the autotune process", whatever the boiler is doing. The web UI already receives the boiler temperature twice a second, so it can check the start condition itself and say what it found.

Reading the autotune code (`Heater::loopAutotune`, `Autotune`) and running the `Autotune` class against model boilers shows what a valid start is:

- **The temperature must not be rising.** The test measures a baseline slope with the heater off for the first samples, then waits for the slope to exceed that baseline by 0.1 °C/s. Started while the boiler is still heating (the display leaves brew mode at that moment), the baseline is the heating slope, no reaction is ever detected, and the heater stays at full power until the time limit or until 125 °C, where the controller stops with a thermal fault that only a restart clears.
- **There must be room to rise.** The test only ends once the temperature is 10 °C above where it started, and it is stopped as a thermal fault above 125 °C (`MAX_AUTOTUNE_TEMP`, the controller's own reading, which is the displayed temperature plus the offset).

Nothing in the code needs the boiler to be as cold as 50 °C: in the model a test started at 95 °C and cooling gives gains within 10 % of a cold start. 50 °C is upstream's published figure and leaves at least 45 °C under the 125 °C stop at the largest offset the display allows (30 °C), so it is kept as the limit.

## What Changes

- **The start notice uses the measured temperature.** Above the autotune inputs the tab shows one of four notices:
  - the boiler is below the limit and its temperature is not rising: a plain confirmation with the reading, no warning;
  - the boiler is at or above the limit: a warning with the reading, saying to wait until it is below the limit;
  - the boiler is below the limit but its temperature is rising: a warning with the reading, saying to switch to standby and wait until it stops rising;
  - the temperature cannot be verified: the warning shown today.
- **A reading counts only when it can be verified**: the web socket is connected, the newest status frame is recent, and it carries the controller's diagnostics (`bd`, which the display leaves out when they are stale or the controller sends none) with no fault flag, no trip reason and a raw temperature.
- **The limit is one constant**, `AUTOTUNE_MAX_START_TEMP`, and every message that names the limit takes it from there.
- **The Start button is unchanged.** The notice warns; it does not block.

Runs in the browser. It ships in the display's web assets, so it reaches the machine with a display update; no firmware code changes on either board. `PROTOCOL_VERSION` does not change. Not a breaking change.

Out of scope:

- Refusing a start on the display or the controller, or disabling the Start button.
- The autotune algorithm, heater control and every safety limit.
- A new field in the status frame: `ct` and `bd` are already there.
- The text shown while a test runs and after it fails.

Upstream candidate: not as it is. The check needs `bd`, which only the fork's display sends; with upstream firmware it would always show today's warning.

## Capabilities

### New Capabilities
- `autotune-start-check`: what the web UI says about the boiler before a PID autotune starts, and when it treats the temperature as known.

### Modified Capabilities

None.

## Impact

- New: `web/src/utils/autotuneStart.js` (the check and the limit), `web/src/components/AutotuneStartNotice.jsx`, `web/test/autotune-start.test.js`.
- Edited upstream files: `web/src/pages/Settings/tabs/CalibrationTab.jsx` (the warning becomes the component), `web/src/services/ApiService.js` (one line keeps `bd` in the status), and the eight `web/src/locales/*/messages.po` (one message changed, three added).
- `FORK.md`: the new entry under "What differs from upstream".
