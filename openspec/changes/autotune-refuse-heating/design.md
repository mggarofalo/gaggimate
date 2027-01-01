## Context

`Controller::autotune` (`src/display/core/Controller.cpp`) is the only way a test starts; its one caller is `WebSocketHandler::handleAutotuneStart`. It returns silently when a process is active or the machine is not ready, switches to standby if needed, and sends the start to the controller. The controller then keeps the heater off for the first N samples (6 from the web UI, one a second), takes the slope over them as the baseline, and steps to full power (`Heater::loopAutotune`, `Autotune::primeBaselineSlope`). A reaction is a slope more than 0.1 °C/s above the baseline.

The display gets a sensor report about every 250 ms. `BoilerTelemetryPlugin::onReport` (comms task) holds each one with the displayed temperature and the controller's diagnostics: fault flags, trip reason, raw temperature and `heaterOnFraction`, the relay's on-time over about the last second. The status frame is built on the main loop; web socket requests arrive on the network task.

Two independent design opinions and a synthesis were taken for this change, as the owner's rules ask for design work. They agreed on the structure below. They differed on whether heater on-time should count; the model settled it.

## Goals / Non-Goals

**Goals:** refuse the starts the model shows to end in the runaway; one definition of "heating"; a visible reason for every start that does not happen.

**Non-Goals:** refuse on anything but heating; make the display wait and start later; change the controller.

## Decisions

**What "heating" is.** Either of:

1. The controller reported `heaterOnFraction` above 0 in the last 30 s. The dead time is why: heat put in during the last L seconds has not reached the sensor. In the model (the compiled `Autotune` class, dead time 8 s, 1 °C/s), 5 s of heating ended straight before the start gives a baseline near the full-power slope and the test runs to the 125 °C stop; 3 s makes it find a dead time more than twice the one it finds from rest. 30 s is the largest dead time `Autotune.h` names for espresso boilers.
2. The newest reading is more than 1 °C above one taken 10 to 20 s earlier (0.1 °C/s, the test's own `epsilon`), as the web UI's notice had it. This covers heat that is still arriving after the 30 s, and anything else that warms the boiler.

Both apply at any temperature. Considered: applying the heater rule only below 50 °C, so that a machine holding brew temperature could still start at once with the "too hot" warning. Rejected: it leaves a boiler above 50 °C that has just begun to heat hard unrefused, it is one more condition, and the cost of dropping it is small, since a hot machine has to be put in standby to cool anyway. Considered: the mode instead of the relay's on-time (heating whenever the display is not in standby). Rejected: the on-time is what the controller measured, and it is 0 in a heating mode whose target is below the boiler's temperature.

**When the display cannot tell**, the verdict is `unknown` and the start is allowed: no verified report in the last 3 s, or (with the heater off) no verified report 10 to 20 s old to compare with. A report is verified as in the web UI before: it carries diagnostics with no fault flag, no trip reason and a raw temperature above 0. Unverified reports are left out of the history; they do not clear it. So a controller without diagnostics is never refused, and a display that has just started does not refuse for its first 10 s.

**Where the rule lives.** `src/display/core/AutotuneStart.h`, no Arduino types: `autotune_start::Tracker` keeps one sample a second for 30 s behind a mutex (three tasks use it), `verdict(nowMs)` returns `Heating`, `Steady` or `Unknown`, and `decide(busy, verdict)` returns `Started`, `Busy` or `Heating`. `Controller` owns the tracker, so `autotune()` depends on no plugin; `BoilerTelemetryPlugin::onReport` feeds it, because that is where the temperature and the diagnostics are together (the client has one diagnostics callback and the plugin holds it).

**The web UI shows the display's verdict.** `BoilerTelemetryPlugin::addStatus` adds `ats` (`heating`, `steady`, `unknown`) to the fast status frame. `autotuneStartCheck` becomes: socket connected, newest telemetry frame at most 3 s old and carrying `ats`; then `heating` if the display says so, `hot` at or above `AUTOTUNE_MAX_START_TEMP`, `ready` otherwise; anything else `unknown`. The trend code and the `bd` line in `ApiService` go. The 50 °C limit stays in the web UI only: the display does not refuse on it, so it has no use for the number. Considered: keeping the web UI's own check and pinning the two with shared test vectors. Rejected: the two sample at different rates with different clocks, so they would disagree at the threshold with the same numbers.

**How a refusal reaches the page.** `handleAutotuneStart` replies `res:autotune-start` with the request's `rid`, `success`, and `reason` (`heating` or `busy`) when it is false, as `res:flush:start` does. The reason is a code; the page is localised. `CalibrationTab.jsx` sends the start as before and listens for the reply beside its listeners for the result and the failure; on `success: false` it leaves the spinner and shows a warning above the form that says the test was not started and why. Without a reply nothing changes, so a display that does not answer behaves as today. Considered: `apiService.request`, which matches the reply by `rid`. Rejected: it rejects after 30 s and when the socket is closed, and both would need handling that upstream's `send` does not. The Start button stays enabled: disabling it would put a copy of "heating refuses" in the page, and the reply is needed anyway for the race between a status frame and a click.

**Upstream files edited, and why a new file could not hold the edit:**

- `src/display/core/Controller.h` and `.cpp`: `autotune` is the gate every start passes; it gains a return value and two lines. The tracker is a member with an accessor.
- `src/display/plugins/WebSocketHandler.cpp`: `handleAutotuneStart` sends the reply.
- `web/src/pages/Settings/tabs/CalibrationTab.jsx`: one more listener and one state for the reply; the notice is told of a refusal.
- `web/src/services/ApiService.js`: the fork's one line in `_onStatus` keeps `ats` where it kept `bd`.
- `web/src/locales/*/messages.po`: one message reworded, three added.
- `platformio.ini`: the suite's line in the comment above `[env:native]`.

## Risks / Trade-offs

- A machine holding brew temperature is refused until it has been in standby for 30 s → the notice says so before the click, and the reply says so after it.
- `unknown` allows a start, so a heating boiler is not refused in the display's first 10 s, or with a controller that sends no diagnostics → as before this change; the notice shows the old warning then.
- The numbers come from a model, not the machine → the 30 s is the code's own bound on dead time, and the rise rule backs it.
- A phone app build of the web UI talking to a display without `ats` shows the old warning always → it loses yesterday's "still heating up" notice there; the fork ships the web UI inside the display image.
