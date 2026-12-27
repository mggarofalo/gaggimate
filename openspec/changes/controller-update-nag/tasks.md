## 1. Refactor (behaviour unchanged)

- [ ] 1.1 Add the private method `GitHubOTA::controllerUpdateRequired()` with the existing comparison and call it at the four controller comparisons in `GitHubOTA.cpp`; the display and controller builds still compile

## 2. The rule

- [ ] 2.1 Add `lib/OTA/src/ControllerUpdatePolicy.h` (`controller_update::required`) and `test/test_controller_update_policy/` (fork suffix only, newer upstream version, equal versions, older release, controller on a fork build, unknown controller version, no release checked yet); name the suite in the comment above `[env:native]` in `platformio.ini`; make `controllerUpdateRequired()` use it

## 3. Fork bookkeeping

- [ ] 3.1 List the new paths and edited upstream files in FORK.md, and say under "Version tags" what the controller is offered
