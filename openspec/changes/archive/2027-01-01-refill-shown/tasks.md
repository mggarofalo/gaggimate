## 1. The rule

- [x] 1.1 `src/display/core/StandbyAfterRefill.h`: whether standby leaves steam first, and the latch; `test/test_standby_after_refill/` covers the scenarios of the second and third requirements

## 2. The display applies it

- [x] 2.1 `RefillProcess`, `Process::isRefill()`, `Controller::isRefilling()`; the plugin's runs are refills
- [x] 2.2 `Controller::requestStandby()`, the wait in `loop`, the cancel in `setMode`; the five callers that ask for standby use it
- [x] 2.3 The water and grind actions stop the process before the mode changes
- [x] 2.4 `RefillNotice` on the brew screen
- [x] 2.5 Simulator: `ui` reports mode, refill and wait; `standby request`; `scripts/refill_simtest.py` covers steam to brew, to standby, to water, standby during a refill, the cancel, the timeout and the plugin off; stills

## 3. Checks and bookkeeping

- [x] 3.1 FORK.md lists the new paths and edited upstream files; the suite is named in `platformio.ini`
- [x] 3.2 The checks in FORK.md under "CI"; `openspec validate refill-shown --strict`
