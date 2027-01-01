## Why

The web UI now warns before a PID autotune when the boiler is still heating up, but nothing stops the start. The display switches to standby and starts the test at once, so the heat already put into the boiler is still arriving at the sensor while the test takes its baseline. The test then finds no reaction and the heater runs at full power until the time limit or the controller's 125 °C stop, a thermal fault that only a restart clears. The owner decided that the display is to refuse such a start.

Running the `Autotune` class against model boilers showed that a rising reading is not the whole of "heating". With a dead time of 8 s and a heating rate of 1 °C/s, 5 s of heating straight before the start already ends in the 125 °C stop, and with a longer dead time the reading has not moved at all when the start arrives. So the heater's recent on-time counts too.

The rule also existed only in the web UI, computed from the page's own history of status frames. A refusal on the display needs the rule on the display, and two copies would drift.

## What Changes

- **The display refuses an autotune start while the boiler is heating.** Heating means: the controller reported the heater on at any time in the last 30 s, or the boiler temperature is more than 1 °C above a reading taken 10 to 20 s earlier. When the display cannot tell, it allows the start, as before.
- **Every start request is answered.** The display replies `res:autotune-start` with `success` and, when it did not start, a `reason`: `heating`, or `busy` for the starts it already dropped silently (a process is running, or the machine is not ready). The web UI shows why the test was not started where it used to show a spinner that never ended.
- **The rule lives on the display only.** The display publishes its verdict on the boiler (`heating`, `steady` or `unknown`) in the status frame as `ats`, and the web UI's notice shows it. The web UI's own trend computation is removed, and with it the 10 s of the old warning after a page reload. The 50 °C limit stays in the web UI, where it is advice.
- **A boiler that is hot and heating is now told it is heating**, not that it is too hot: it will be refused, so that is what the notice must say.
- The Start button is unchanged. "Too hot" and "unknown" still warn and allow.

Runs on the display and in the browser. No controller code changes, and `PROTOCOL_VERSION` does not change: the rule uses the temperature and the diagnostics the controller already sends. Not a breaking change. A controller that sends no diagnostics (stock firmware) gives the verdict `unknown`, so its starts are never refused.

Out of scope:

- The autotune algorithm, heater control and every safety limit.
- Refusing a start because the boiler is too hot, or disabling the Start button.
- Waiting on the display until the boiler is at rest and then starting by itself.
- The controller refusing a start.

Upstream candidate: the reply to `req:autotune-start` is (it ends the endless spinner). The refusal is not as it is: it needs the fork's diagnostics.

## Capabilities

### New Capabilities

None.

### Modified Capabilities
- `autotune-start-check`: the display decides whether the boiler is heating, refuses a start while it is, answers every start request, and tells the web UI its verdict; the web UI shows it.

## Impact

- New: `src/display/core/AutotuneStart.h` (the rule), `test/test_autotune_start/`.
- Edited fork files: `src/display/plugins/BoilerTelemetryPlugin.cpp` (feeds the rule, publishes `ats`), `web/src/utils/autotuneStart.js`, `web/src/components/AutotuneStartNotice.jsx`, `web/test/autotune-start.test.js`.
- Edited upstream files: `src/display/core/Controller.h` and `.cpp` (`autotune` returns what it did; the tracker), `src/display/plugins/WebSocketHandler.cpp` (the reply), `web/src/pages/Settings/tabs/CalibrationTab.jsx` (reads the reply), `web/src/services/ApiService.js` (the line that kept `bd` now keeps `ats`), the eight `web/src/locales/*/messages.po`, `platformio.ini` (the new suite in the comment).
- `FORK.md`: the entry under "What differs from upstream".
- A new display build has to be installed through the update flow.
