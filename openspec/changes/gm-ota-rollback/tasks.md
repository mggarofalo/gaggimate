## 1. Refactoring (behaviour unchanged)

- [ ] 1.1 `WebUIPlugin::loop` reads the update check's interval from one local, still `UPDATE_CHECK_INTERVAL`
- [ ] 1.2 `controller_update::required` is written as "which rule applies, then that rule", still `major.minor.patch` for every controller; `test/test_controller_update_policy/` links `semver.c` and still passes

## 2. The rule and the ESP-IDF calls

- [ ] 2.1 `lib/ImageRollback/src/ImageConfirmation.h`: `HealthHold`, `DisplaySession`, the controller's and the display's evidence and what each is still waiting for; `test/test_image_confirmation/` covers the hold (a break restarts it, the clock wrap), the session (first message, silence, link drop, a message that lands after the clock was read) and each missing piece of evidence on each board
- [ ] 2.2 `RunningImage.h` and `.cpp`: state at boot, confirm, revert, arm and cancel a deadline, and `verifyRollbackLater()`; `sim/platform/running_image_sim.cpp` answers from `GAGGIMATE_SIM_IMAGE`
- [ ] 2.3 `platformio.ini`: the suite in the comment above `[env:native]`, the include path for the native and simulator environments
- [ ] 2.4 Both firmware builds link the override: `verifyRollbackLater` in `firmware.elf` is the library's, not the core's

## 3. Controller

- [ ] 3.1 `SystemInfo.image_state` in the protocol; `GaggiMateServer::setImageState`; `PROTOCOL_VERSION` unchanged
- [ ] 3.2 The self-test in `GaggiMateController`: the session from `handlePing` and the connection callback, the sensor evidence, the check in `loop()`, the log lines, the `S` summary line
- [ ] 3.3 `sizeof(gaggimate_Payload)` is unchanged and the stock-compatibility suite still passes with the new field
- [ ] 3.4 The start-up guard: armed in `src/controller/main.cpp`, cancelled before `brewTemperature->setup()`
- [ ] 3.5 `BleOtaReceiver::beginUpdate` and `UartOtaReceiver::handleBegin` refuse while the image is pending
- [ ] 3.6 No line of `Heater`, `Max31855Thermocouple`, `ThermocoupleReadings`, `OverTemperatureLatch`, `ControllerFault`, `PingWatchdog`, `stopOutputs`, `handlePingTimeout` or `thermalRunawayShutdown` changes (checked with `git diff --stat` against the base)

## 4. Display

- [ ] 4.1 `ImageRollbackPlugin`: the evidence, the hold, the confirmation, the progress and result log lines, the stored controller flag and revert reason; registered in `Controller.cpp`
- [ ] 4.2 The deadline, armed in `src/display/main.cpp`
- [ ] 4.3 `WebUIPlugin`: the 30 s interval while pending, `ota:update:checked`, the refusal in `handleOTAStart`, and `displayImage`, `displayRevertReason`, `controllerImage` in `res:ota-settings`
- [ ] 4.4 `GaggiMateClient::controllerImageState()` on the device and in the simulator's mock
- [ ] 4.5 Web UI: `imageState.js` with `web/test/image-state.test.js`, `UpdateNotice.jsx`, mounted in the System tab, update buttons disabled while pending; checked in the simulator with `GAGGIMATE_SIM_IMAGE`

## 5. Which releases the controller is offered

- [ ] 5.1 `controller_update::required` uses the full comparison when the controller's suffix starts with `fork`; the suite covers every scenario in the `release-channel` delta

## 6. Bench, documentation and checks

- [ ] 6.1 `docs/ota-rollback-bench.md` and `scripts/ota_bench_otadata.py` (checked against the framework's `boot_app0.bin`)
- [ ] 6.2 FORK.md: the new paths and edited upstream files, "Cutting a release" and "Version tags" rewritten for rollback and the new controller rule; AGENTS.md and `openspec/config.yaml` no longer say there is no rollback
- [ ] 6.3 `scripts/ota_testbench.sh`, `pio test -e native -i "test_ota_*"`, the web lint and tests, `pio run -e controller`, `-e display`, `-e display-headless`, `-e display-sim`; `openspec validate gm-ota-rollback --strict`
