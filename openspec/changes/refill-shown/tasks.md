## 1. The rule

- [ ] 1.1 `src/display/core/StandbyAfterRefill.h`: whether standby leaves steam first, and the latch; `test/test_standby_after_refill/` covers the scenarios of the second and third requirements

## 2. The display applies it

- [ ] 2.1 `RefillProcess`, `Process::isRefill()`, `Controller::isRefilling()`; the plugin's runs are refills
- [ ] 2.2 `Controller::requestStandby()`, the wait in `loop`, the cancel in `setMode`; the five callers that ask for standby use it
- [ ] 2.3 The water and grind actions stop the process before the mode changes
- [ ] 2.4 `RefillNotice` on the brew screen
- [ ] 2.5 Simulator: `ui` reports mode, refill and wait; `standby request`; `scripts/refill_simtest.py` covers steam to brew, to standby, to water, standby during a refill, the cancel, the timeout and the plugin off; stills

## 3. Checks and bookkeeping

- [ ] 3.1 FORK.md lists the new paths and edited upstream files; the suite is named in `platformio.ini`
- [ ] 3.2 The checks in FORK.md under "CI"; `openspec validate refill-shown --strict`
