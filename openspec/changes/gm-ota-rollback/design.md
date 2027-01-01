## Context

Checked on 2027-01-01 against Arduino-ESP32 2.0.17 (ESP-IDF 4.4.7), the platform both boards build on:

- `tools/sdk/esp32s3/sdkconfig` has `CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE=y` and `CONFIG_APP_ROLLBACK_ENABLE=y`. The bootloaders read back from both boards are byte-identical to that prebuilt one, and both partition tables have two app slots.
- `initArduino()` (`cores/esp32/esp32-hal-misc.c`) confirms a pending image before `setup()` unless the weak `verifyRollbackLater()` returns true. Nothing in `src` or `lib` overrides it.
- An update written with `esp_ota_set_boot_partition()` is recorded as *new*; the bootloader turns that into *pending* on the first boot and into *aborted* on any later boot that finds it still pending. Arduino's `Update` class, which the controller's UART receiver uses, ends with the same call.
- While the running image is pending, `esp_ota_begin()` refuses (`Running app has not confirmed state` is in `libapp_update.a`). `Update.begin()` writes the partition directly and does not check.
- The bootloader logs nothing (`CONFIG_BOOTLOADER_LOG_LEVEL_NONE`). The task watchdog (5 s, panics) watches only core 0's idle task; `setup()` and `loop()` run on core 1, so an endless loop there resets nothing.
- USB flashing writes `boot_app0.bin` to the boot-selection sector: slot 0, state undefined. That is not pending, so a USB-flashed image is never tested.
- An image's description (`esp_app_desc`) is a constant of the prebuilt libraries (`esp-idf: v4.4.7 …`, project `arduino-lib-builder`). It does not hold this project's version, so a failed image cannot be named on the device.
- The display's first update check runs 30 minutes after its web server starts (`lastUpdateCheck = millis()` in `WebUIPlugin::start`).

The shape (override the hook, observe-only self-test, controller confirms on the display link and never reverts on a timer, second update refused, report the rollback) comes from the `gm-idf-migration` report. The points below are where this design decides something the report left open or changes something it said. They went through two independent opinions and a synthesis by a third agent, which checked the claims against the source; what each said is in the pull request.

## Decisions

**One small library holds the rule and the ESP-IDF calls, apart.** `lib/ImageRollback/src/ImageConfirmation.h` has the rules and no Arduino or ESP-IDF types; `test/test_image_confirmation/` covers it. `RunningImage.h` declares five functions (state, confirm, revert, arm a deadline, cancel it) and `RunningImage.cpp` implements them with `esp_ota_*` and `esp_timer`, and defines `verifyRollbackLater()`. The simulator has its own implementation (`sim/platform/running_image_sim.cpp`), set from an environment variable, so the display's plugin and the web notice can be exercised on a desk. The override sits in the same file as functions both boards call, so the linker always takes that file from the library and the strong definition replaces the core's weak one; the build is checked for that (task 2.4).

**The controller confirms on a sustained session, not on the first frame.** The report said "on the first valid frame from its paired display". This week a controller build overflowed the Bluetooth host task's stack about a second after the display connected, on every connection, in the code that acknowledges the first frame. A first-frame rule would have confirmed that image and then crash-looped on a confirmed image, which is the case rollback exists for. So: a session alive for 30 s (fifteen pings, and longer than one 20 s ping-watchdog period). This is still not a timer that reverts: if the 30 s never complete, nothing happens and the image stays pending. "Paired" needs no check of its own: the comms characteristics require an encrypted link, and the controller accepts only its bonded display outside a pairing window; over UART the display is wired.

**What "alive" means.** A message handled by `handlePing()` (a ping or any control message) over the current link, the last one at most 6 s old (three pings). A link drop ends the session at once, so a display that connects, sends one frame and comes back 25 s later has not held a session.

**The sensor evidence.** `SensorDiagnostics` already says whether the thermocouple loop has taken a sample (`rawTemperature` is not 0) or counted a failed read (`readErrors`). A sensor type without diagnostics (the dual boiler's thermistors) counts once it reads above 0. A fault is as good as a reading: the loop ran and the shutdown path works, and refusing to confirm on a broken thermocouple would not make the image any worse or better.

**No thresholds on stack or heap.** One opinion asked to require a margin on the Bluetooth host task's stack. There is no measured figure to set it from, and a threshold set too high would keep a good image from ever confirming. The confirmation log line prints the figure instead, so the bench run records it.

**The controller's start-up guard is an exception to "never on a timer", and bounded.** Both opinions and the synthesis asked for it. The report's reason for the rule is that a controller that cannot find its display must keep doing its job. A controller stuck in `setup()` has no job: it has not started its temperature or heater task, and without the guard it sits there until someone power-cycles the machine. The guard is a one-shot `esp_timer`, armed in `src/controller/main.cpp` before `controller.setup()`, for a pending image only, and cancelled on the line before `brewTemperature->setup()`, which is the first line that creates a thermal task. So it cannot fire once any temperature or heater task exists, which keeps the requirement that thermal behaviour is the same while pending. 60 s: the normal path to that line is the 5 s delay plus board detection, storage, I2C and Bluetooth start, a few seconds more; board detection that fails ends in its own restart after about 12 s. A hang after that line is not covered and still needs a power cycle. To remove the exception, delete the two calls; nothing else depends on it.

**The display must show it can fetch its replacement.** A display image that boots, draws and cannot complete a TLS download can never be updated over the air again. The next release that refreshes the pinned certificates is exactly the release that could do that. So confirmation needs one successful update check. To keep the self-test observing, it reads the result of the ordinary check (`ota:update:checked`, triggered by `WebUIPlugin::loop` after `checkForUpdates()` with whether a version was read); the one thing it changes is how soon that check runs while the image is pending, 30 s instead of 30 minutes. The check needs the main loop, the web server (it only runs once the server has started), Wi-Fi, TLS and the certificates, so those need no evidence of their own. Wi-Fi and the tasks are looked at again on every pass, so the 60 s hold means something after the check.

**Wi-Fi is required.** A display can legitimately boot with no network, but not a pending one: the image was downloaded over that network minutes earlier and the credentials are stored. If the router happens to be down, the image is reverted, which costs one more click; confirming an image that cannot join costs a laptop at the machine.

**The controller link is required only if it was there when the update began.** A display that can no longer reach the controller cannot make coffee and cannot deliver a controller update, and the planned display migration changes exactly that code. But a display on a bench has no controller. So `ota:update:start` stores one flag in the display's settings storage, whether the controller was connected, and the pending image reads it. Any boot that is not pending clears it, so an image delivered some other way never finds a stale one. In an update of both boards the two pending images compose: the controller's needs the display, the display's needs the controller, and if either is bad the display reverts at its deadline and the controller at the next power cycle, back to the pair that worked.

**The display reverts at a deadline; 5 minutes.** One `esp_timer`, armed first thing in `setup()` for a pending image only. Its callback runs on the timer task, so a hang in `setup()` or in the main loop does not stop it. It stores the unmet condition, calls `esp_ota_mark_app_invalid_rollback_and_reboot()`, and if that reports that no other image can be booted, keeps running and says so. Five minutes covers the 10 s join window, several 30 s rejoin attempts and two update checks even if one sits through the 120 s TLS timeout. The restart is not held back for a shot in progress: the display is then one that cannot be updated, and the controller's ping watchdog stops the outputs 20 s after any display restart, as today.

**A second update is refused at the door on both boards.** On the display, `handleOTAStart` refuses while the display's image is pending, for either board, and sends the web UI the failed phase. That also keeps the deadline from restarting the display in the middle of a controller transfer. On the controller, `BleOtaReceiver::beginUpdate` and `UartOtaReceiver::handleBegin` refuse before anything is erased. Writing the other slot would destroy the image the board falls back to.

**The controller reports a state, in `SystemInfo`.** One optional enum, `image_state` (field 5): 0 unknown (stock), confirmed, pending, rolled back. `SystemInfo` is sent on connect and after the first ping, so the display always has the state the controller booted with; "rolled back" cannot change during a boot. It is not sent again at confirmation, because the display re-sends the whole configuration on every `SystemInfo`. So `controllerImage` can read `pending` after the controller has confirmed; the web UI shows nothing for a pending controller, and the controller's serial log and `S` summary are the place to see it confirm. The field does not grow `gaggimate_Payload` (checked in task 3.3 against the guard in `Endpoint.h`). If upstream takes field 5, move the fork's field; both boards tolerate a missing value.

The first delivery of this change has no notice if it fails: the controller falls back to a build without the field. The web UI then shows the old controller version with the update still offered.

**The controller version rule follows the controller.** Options were: (a) the display's full comparison for every controller; (b) keep `major.minor.patch`; (c) the full comparison when the controller runs a fork build. (b) leaves fork-only controller changes on USB, which is what this change is meant to end. (a) brings back the 27 December problem for a stock controller: a badge that never clears and an update of both boards that flashes stock hardware with a fork image nobody chose. (c) offers fork releases to a controller someone has already put a fork build on. Both boards of a release are built from one commit, and that pair is the only one a release tests; leaving the controller behind makes the untested mixed pair the normal one. The web UI keeps its three buttons, so "Update display" is still there for a display-only release. After a rollback the release stays offered: a power cut in the pending window reverts a good image, so trying again must stay possible, and nothing retries by itself.

**The notice is in the web UI.** `web/src/utils/imageState.js` turns the status frame into the notices (tested with `node --test`), `UpdateNotice.jsx` shows them in the System tab above the versions, in plain English as the fork's other web components are. The touch screen shows no free-form notice without an edit to `DefaultUI.cpp`: its status line appears only when the machine is not ready, and the warning labels only in the brew confirmation. That edit waits for the branch that is changing those files.

## Upstream files edited

- `src/controller/main.cpp`, `src/display/main.cpp`: one line each at the top of `setup()` arms the guard. It must be the first thing `setup()` does, and the controller's must be outside `GaggiMateController::setup()` so it covers all of it.
- `lib/GaggiMateController/src/GaggiMateController.h` and `.cpp`: the self-test's members; one line in `handlePing` and one in the connection callback (the session), one before `brewTemperature->setup()` (cancel the guard), one at the end of `setup()`, one call in `loop()`, one line in the `S` summary, and the image state passed to `_comms.init`. The evidence lives in this class.
- `lib/NanoPbComm/proto/gaggimate.proto`: `ImageState` and `SystemInfo.image_state`.
- `lib/NanoPbComm/src/GaggiMateServer.h` and `.cpp`: `setImageState`, one assignment in `setSystemInfo`.
- `lib/NanoPbComm/src/GaggiMateClient.h` and `.cpp`: `controllerImageState()`, one assignment in the `SystemInfo` handler. `sim/comms/GaggiMateClient.h` gets the same accessor.
- `lib/NanoPbComm/src/ble/BleOtaReceiver.cpp`, `uart/UartOtaReceiver.cpp`: the refusal, three lines each. The receivers are where an image is accepted.
- `src/display/core/Controller.cpp`: registers the plugin.
- `src/display/plugins/WebUIPlugin.cpp`: the refusal in `handleOTAStart`, the interval and the `ota:update:checked` event in `loop()`, three fields in `updateOTAStatus`.
- `web/src/pages/Settings/tabs/SystemTab.jsx`: mounts the notice and disables the update buttons while the display's image is pending.
- `platformio.ini`: the new suite and include path for the native and simulator environments.

## Bench procedure

`docs/ota-rollback-bench.md` (task 6.1) is the procedure: how to build the deliberately bad images in a scratch worktree (never committed), the two ways to deliver them, which is faithful to the real path and which is a shortcut, and the serial lines and boot-selection contents that mean pass and fail for each run. `scripts/ota_bench_otadata.py` decodes a dump of the boot-selection sector and builds the one the shortcut writes.

## Risks and what is unverified until the bench runs

Nothing here has run on a board. Read from source and from the prebuilt libraries, not observed:

- That an image written by the display's `esp_ota_*` path, by the controller's Bluetooth receiver and by `Update` (UART) boots as pending on these bootloaders. Everything else rests on this.
- That the bootloader reverts a pending image on a power cut, a panic and a restart, and that the previous image then reports the failed slot through `esp_ota_get_last_invalid_partition()`.
- That `esp_ota_mark_app_invalid_rollback_and_reboot()` and `esp_restart()` work from an `esp_timer` callback while the main task is hung, and that the display's deadline (a log line, a settings write and the revert) fits the timer task's 4096-byte stack. If it does not, the panic still reverts the image and only the reason is lost.
- The time a good controller image takes to reach the line that cancels the guard (estimated under 10 s against 60 s).
- That the display's update check succeeds within the 5 minutes on the machine's network, with the Bluetooth link up.
- That writing the boot-selection sector at confirmation (one sector erase and write, as a settings write does) disturbs nothing on the controller. It happens once per update, from the main loop.
- The figure the confirmation line prints for the Bluetooth host task's stack.

Risks accepted:

- A good display image is reverted when the network or GitHub is down for its first 5 minutes. The notice says why; the update can be started again.
- A good controller image is reverted if the machine is switched off within about 40 s of the display reconnecting after an update. It is offered again.
- A controller image that hangs after its thermal tasks start stays hung until a power cycle, and then reverts.
- An image that runs well for its hold time and misbehaves later is confirmed. Rollback catches images that do not come up; it does not test the firmware.
- A deliberate restart while an image is pending reverts it like any other reset: saving settings with a restart or Improv provisioning on the display, a changed machine hardware configuration on the controller. The update is offered again.
- A dual-boiler controller whose thermistor is in fault from the start never confirms, because that sensor type keeps no diagnostics to tell a fault from no sample yet. This machine has the thermocouple, which does.
- In an update of both boards the controller can complete its session with the old display image while the new one downloads. If the new display image then reverts, the pair is the new controller with the old display, which did hold a session together.
- The display's hold is not sampled while an update check blocks the main loop, so a drop and return of Wi-Fi inside one check goes unseen.
- A rebase that drops the `handlePing` line leaves the controller never confirming: every update would revert at the next power cycle. The native suite covers the rule, not the call sites; the bench run after a rebase does.
