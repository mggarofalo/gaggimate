## 1. Refactoring (behaviour unchanged)

- [ ] 1.1 `Controller::autotune` returns whether it started (`autotune_start::StartResult` from the new `src/display/core/AutotuneStart.h`: `Started` or `Busy`); its caller ignores the result for now

## 2. The rule on the display

- [ ] 2.1 `autotune_start::Tracker`, `verdict` and `decide` in `AutotuneStart.h`; `test/test_autotune_start/` covers every scenario of the rule, the sampling, the mutex-free edge cases (empty, stale, `millis()` wrap) and `decide`
- [ ] 2.2 `Controller` owns a tracker; `BoilerTelemetryPlugin::onReport` feeds it and `addStatus` publishes `ats`
- [ ] 2.3 `Controller::autotune` refuses while the verdict is `Heating`, before it changes the mode
- [ ] 2.4 `WebSocketHandler::handleAutotuneStart` replies `res:autotune-start` with `rid`, `success` and `reason`

## 3. The web UI

- [ ] 3.1 `ApiService` keeps `ats` as `status.autotuneStart` (in place of `bd`); `autotuneStartCheck` uses it and loses its trend code; `web/test/autotune-start.test.js` follows
- [ ] 3.2 `AutotuneStartNotice` says "heating"; `CalibrationTab` listens for `res:autotune-start` and the notice shows why a start was refused; the messages are translated in all eight catalogues

## 4. Checks and bookkeeping

- [ ] 4.1 `FORK.md` and the suite's line in `platformio.ini`
- [ ] 4.2 `pio test -e native -f test_autotune_start`, the web lint and tests, `pio run -e display` and `-e display-sim`; `openspec validate autotune-refuse-heating --strict`
- [ ] 4.3 Against the simulator in a browser: each notice, a refused start in brew mode (the machine stays in brew mode), a start at rest
