## Context

`CalibrationTab.jsx` renders a fixed warning. The status frame the web UI merges in `ApiService._onStatus` has the displayed boiler temperature (`ct`, every 500 ms) and, from the fork's display, the controller's diagnostics (`bd`: raw temperature `rt`, fault flags `f`, and more). `BoilerTelemetryPlugin::addStatus` leaves `bd` out when the newest diagnostics are older than 2 s or the controller sent none, so its presence says the controller link is alive and the reading is fresh. `ApiService` keeps the last 600 telemetry frames in `history`, each with the time it arrived.

## Goals / Non-Goals

**Goals:** say what the boiler is doing before a test; never confirm a start the code shows to be invalid; fall back to today's warning whenever the reading cannot be verified.

**Non-Goals:** block a start; change what the display or the controller does with `req:autotune-start`.

## Decisions

**What "fine" is.** Two conditions, both from the code:

1. Below `AUTOTUNE_MAX_START_TEMP`, 50 °C as displayed. The hard bound in the code is 125 °C raw (`MAX_AUTOTUNE_TEMP`) less the 10 °C the test must rise before it can finish (`temperature > initialTemp + 10.0f` in `Autotune::handlePostReactionSample`). Run against integrator-plus-lag model boilers at one sample a second with a window of 6, the `Autotune` class finishes 10 to 25 °C above the start for heating rates up to 2 °C/s, and 48 °C above it at 3 °C/s. At 50 °C displayed the raw temperature is at most 80 °C (largest offset 30), which leaves 45 °C. A limit of about 70 °C would pass the same check; 50 °C is upstream's figure and is kept. Considered: comparing the raw temperature with a raw limit. Rejected, because the user sees the displayed temperature everywhere else and the message would name a limit that does not match it.
2. Not rising: at most 1 °C above the reading 10 to 20 s earlier. That is 0.1 °C/s, the `epsilon` the test itself adds to its baseline slope to detect a reaction. In the model, a test started 20 s into a full-power warm-up from cold never detects a reaction and is stopped at 125 °C as a thermal fault; the same start on a slow boiler runs to the time limit. Considered: checking the mode or the heater power instead. Rejected: the temperature keeps rising for the dead time after the heater goes off, which is exactly when the display starts the test.

A boiler that is both too hot and rising gets the "too hot" notice: it has to cool first either way.

**When the reading is known.** All of: the socket is connected; the newest telemetry frame is at most 3 s old (six missed frames); it has `bd` with `f` 0, `tr` 0 and `rt` above 0 (0 means the last read failed; a tripped controller keeps its trip reason until it restarts, also after its fault flags clear, and ignores a start); and for the trend, a frame 10 to 20 s older that passes the same test. Anything else is "unknown" and shows today's warning. So a stock controller, which sends no diagnostics, always gets today's warning, and so does the first 10 s after the page is loaded.

**Where the code goes.** The check is a pure function in `web/src/utils/autotuneStart.js`, free of Lingui and the DOM, so `node --test` covers it, as `waterLevel.js` is. The notice is a new component that reads the `machine` signal itself, so the twice-a-second updates re-render the notice and not the whole tab. It re-renders once a second by a timer too, so a socket that has stopped delivering frames without closing turns the notice to "unknown".

**Upstream files edited, and why a new file could not hold the edit:**

- `web/src/services/ApiService.js`: `_onStatus` is where a status frame becomes `status`; one line there keeps `bd` (or null when a telemetry frame has none). A listener in the component would see only the frames that arrive while the tab is open, and would need 10 s before it could say anything.
- `web/src/pages/Settings/tabs/CalibrationTab.jsx`: the warning is replaced by `<AutotuneStartNotice />`.
- `web/src/locales/*/messages.po`: the existing message gets a placeholder for the limit and moves to the component's file; three messages are added, translated in all eight catalogues as upstream does.

## Risks / Trade-offs

- A limit of 50 °C warns about starts that would work (the model says up to about 110 °C raw) → it only warns, and the limit is one constant.
- The trend needs 10 s of frames → after a reload of the settings page today's warning shows for up to 10 s before the confirmation. Moving between pages keeps the history, so this is rare.
- The model is not the machine → the numbers above justify the margins; they are not a measurement. No autotune run is in the machine's recorded telemetry.
