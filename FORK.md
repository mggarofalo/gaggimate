# This fork

`mggarofalo/gaggimate` is a downstream fork of [jniebuhr/gaggimate](https://github.com/jniebuhr/gaggimate) for one machine. It builds its own display and controller firmware and serves them through the firmware's normal update flow. The licence is unchanged (CC BY-NC-SA 4.0).

## Branches

- `master` is a copy of upstream's `master`. Nothing is committed to it here.
- `downstream` is the line this machine runs, and the default branch. It is `master` (or an upstream release tag) plus the fork's own commits.
- Work happens on short branches with a pull request against `downstream`. Never open one against upstream by accident: `gh pr create --repo mggarofalo/gaggimate --base downstream`.

Remotes: `origin` is this fork, `upstream` is jniebuhr/gaggimate.

## What differs from upstream

Keep this list short. Every entry is something a rebase can break.

- `platformio.ini` and `lib/GaggiMateController/library.json`: SensorLib is pinned to the commit of its tag `v0.2.3` (`e3579bc8`) on GitHub, because the PlatformIO registry stopped serving `lewisxhe/SensorLib @ 0.2.3` on or before 2026-12-30. The source is the same as the registry's 0.2.3 apart from line endings. Drop both edits when upstream changes its pin.
- `platformio.ini`: `-DGM_RELEASE_REPO` points the display's update check at this fork's releases.
- `.github/workflows/fork-ci.yml`: CI for `downstream`.
- `.github/workflows/build.yml`, `build-nightly.yml`, `pr-flash.yml`: one `if: github.repository == 'jniebuhr/gaggimate'` guard each, on the parts that need upstream's update server, signing key or gh-pages.
- Release channel: `src/display/plugins/WebUIPlugin.h` builds `RELEASE_URL` from `GM_RELEASE_REPO` (default upstream's repository).
- Release notes in the web UI (spec `release-channel`): new `web/scripts/release-repo.mjs`, which reads `GM_RELEASE_REPO` from `platformio.ini`, and `web/test/release-repo.test.js`. Edits in `web/vite.config.js` (defines `import.meta.env.RELEASE_REPO`) and `web/src/pages/Settings/PatchNotes.jsx` (the `API` constant). The GitHub link in the navigation and the native app's bundle updates (`web/src/app/updates.js`) still point at upstream, on purpose.
- Web request policy (spec `web-request-policy`): new `src/display/core/OriginPolicy.h` and `test/test_origin_policy/`. Edits in `src/display/plugins/WebUIPlugin.cpp` and `.h` (the Origin middleware, the check in the profile image upload, 405 on settings), `src/display/plugins/WebSocketHandler.cpp` (64 KiB message cap), and `src/display/core/Settings.h` and `.cpp` (the `allowedOrigin` setting).
- Settings secrets (spec `settings-secrets`): edits in `handleSettings` in `src/display/plugins/WebUIPlugin.cpp`.
- Boiler temperature limits (spec `boiler-temperature-limits`): new `src/display/core/TemperatureLimits.h` and `test/test_temperature_limits/`. Edits in `src/display/core/Controller.cpp` (target getters and setters, the raise and lower handlers, `updateControl`), `src/display/core/Settings.h` and `.cpp` (steam, water and offset getters and setters), and `src/display/core/constants.h` (`MAX_TEMPERATURE_OFFSET`).
- Profile ids (spec `profile-ids`): new `src/display/core/ProfileId.h` and `test/test_profile_id/`. Edits in `src/display/core/ProfileManager.cpp` (load, save, delete, exists) and `src/display/core/ProfileImage.h` (`isValidId` delegates to it).
- Shot ids (spec `shot-ids`): new `src/display/core/ShotId.h` and `test/test_shot_id/`. Edit in `handleRequest` in `src/display/plugins/ShotHistoryPlugin.cpp`.
- Client pairing (spec `client-pairing`): new `src/display/core/ClientAuth.h`, `PairingCode.h`, `ClientTable.h`, `PairingControl.h` and `ClientStore.{h,cpp}`; `src/display/plugins/ClientAuthPlugin.{h,cpp}`; `src/display/ui/default/PairingOverlay.{h,cpp}`; `test/test_client_auth/`, `test/test_pairing_code/`, `test/test_client_table/`, `test/client_auth_common/`, and the shared vectors `test/client_auth_vectors.json` with their generator `test/client_auth_vectors.py`; `scripts/client_auth_simtest.py`. Edits in `src/display/core/Controller.cpp` (registers the plugin), `src/display/plugins/WebUIPlugin.cpp` (the token check in the profile image upload), `src/display/plugins/mahlkonig/MahlkonigPlugin.cpp` (the same check in its body handler), `src/display/ui/default/DefaultUI.cpp` (the tap handler on the info screen's QR code), `src/display/plugins/WebSocketHandler.cpp` and `.h` (tells the plugin when a socket opens and closes, drops messages from a socket it no longer admits, `closeClient`) and `src/display/plugins/mDNSPlugin.cpp` (the `id` and `auth` TXT records).
- Web UI pairing (spec `client-pairing`): new `web/src/services/sha256.js`, `auth.js` and `deviceAuth.js`, `web/src/components/PairingPrompt.jsx` and `PairingCard.jsx`, `web/test/sha256.test.js`, `auth.test.js` and `device-auth.test.js`, and `scripts/web_pairing_simtest.py` (a real browser against the simulator; needs Chrome and Playwright, not run by CI). Edits in `web/src/index.jsx` (starts signing before the first request, mounts the pairing dialog), `web/src/services/ApiService.js` (opens its socket through `openDeviceSocket`) and `web/src/pages/Settings/tabs/SystemTab.jsx` (shows the pairing card). The new components use plain English text, not Lingui macros, so the `messages.po` files are untouched.
- Origin check in Grind-by-Sync (spec `web-request-policy`): new `src/display/core/RequestOrigin.h`, which now holds the check `WebUIPlugin::isOriginAllowed` calls. It lists the access point's address (4.4.4.1, a routable public address) only while the Wi-Fi mode includes the access point. Edit in `src/display/plugins/mahlkonig/MahlkonigPlugin.cpp` (one more condition in its body handler).
- Controller updates (spec `release-channel`): new `lib/OTA/src/ControllerUpdatePolicy.h` and `test/test_controller_update_policy/`. Edits in `lib/OTA/src/GitHubOTA.cpp` and `.h` (the four comparisons of the latest release with the controller's version go through `controllerUpdateRequired()`).
- Over-temperature latch: new `lib/GaggiMateController/src/peripherals/OverTemperatureLatch.h` and `test/test_over_temperature_latch/`. It holds the trip and the peak temperature since; `ThermocoupleReadings` (below) feeds it.
- Boiler telemetry (spec `boiler-telemetry`): the controller keeps reading the thermocouple after an over-temperature trip, publishes heater power 0 when it is not regulating, treats a thermocouple sample that is not a finite number as a failed read, and sends `SensorData.diagnostics` (tag 18; `PROTOCOL_VERSION` unchanged). New `lib/GaggiMateController/src/peripherals/ThermocoupleReadings.h`, `BoilerDiagnostics.h` and `HeaterTelemetry.h`; `test/test_thermocouple_readings/`, `test/test_boiler_diagnostics/`, `test/test_heater_telemetry/` and `test/test_sensor_data_compat/`, which holds a copy of stock `v1.10.0`'s protocol definition (`stock/`, see its README; replace it when the stock firmware the fork must work with changes). Edits in `lib/NanoPbComm/proto/gaggimate.proto` (`TripReason`, `BoilerDiagnostics`, the field), `lib/GaggiMateController/src/peripherals/Max31855Thermocouple.cpp` and `.h` (the loop and its state delegate to `ThermocoupleReadings`; the three window constants moved there), `TemperatureSensor.h` (`diagnostics()`), `Heater.h` and `.cpp` (the regulating flag, the meter in `writeOutput`, `getDutyCycle`), and `lib/GaggiMateController/src/GaggiMateController.cpp` and `.h` (`thermalRunawayShutdown` takes a reason, `sendSensorData` fills the diagnostics). If upstream takes tag 18 of `SensorData`, move the fork's field and flash both boards together.
- Boiler telemetry on the display (specs `boiler-telemetry`, `flight-recorder`): the display publishes the controller's diagnostics as `bd` in the fast `/ws` status frame, and on a thermal error writes the last 120 s of sensor reports to `/fr/<n>.csv` on its internal filesystem, read at `GET /api/flight-records`. New `src/display/core/BoilerReport.h` and `FlightRecorder.h`, `src/display/plugins/BoilerTelemetryPlugin.{h,cpp}`, `test/test_flight_recorder/` and `scripts/flight_recorder_simtest.py` (run by hand against the simulator, not by CI). Edits in `lib/NanoPbComm/src/GaggiMateClient.h` and `.cpp` (`onBoilerDiagnostics`, called at the end of the sensor handler) and `src/display/core/Controller.cpp` (registers the plugin).
- BLE host task stack: the controller crashed with `Stack canary watchpoint triggered (nimble_host)` about a second after a display connected, on every connection, once `SensorData.diagnostics` had grown `gaggimate_Payload` from 104 to 124 bytes and `gaggimate_Frame` from 636 to 756. `Endpoint` decodes, ACKs and (on the controller) pumps on NimBLE's host task, which has 4096 bytes of stack by default, and `sendAck` built a whole `Frame` there: 816 bytes of stack against 696 in stock, which still fitted. Two changes, either of which stops the crash. New `lib/NanoPbComm/src/AckFrame.h` writes the ACK's one field directly (`test/test_ack_frame/` holds it to nanopb's encoding of the same `Frame`, so the wire is unchanged); edit in `sendAck` in `lib/NanoPbComm/src/Endpoint.cpp`, which now uses 64 bytes. And `platformio.ini` sets `-DCONFIG_BT_NIMBLE_HOST_TASK_STACK_SIZE=8192` for the controller and every display build. Budget: before these changes the deepest path needed more than 4096 and at most about 4240 bytes (stock's, 140 less, fitted); without the `Frame` the deepest path through `Endpoint` is the pump's (`requestPump`, `pump` and `pumpLocked` use 416 bytes where `sendAck` used 816), so at most about 3850 on the controller. The display pumps on its own task, and ran in 4096 with stock's 696-byte `sendAck`, so its `Endpoint` path now needs at most about 3500. That leaves 4300 or more of 8192 free on both. These are bounds from the compiler's per-function stack sizes (`-fstack-usage`) and from which builds crashed, not a measurement. Read the real figure from `BLE Host Stack Min Free` in the controller's serial `S` summary. Guards, all build-time: `BLE_HOST_STACK_MIN` in `lib/NanoPbComm/src/ble/BleConstants.h`, asserted in `BleServerTransport.cpp` and `BleClientTransport.cpp`, and `MAX_PAYLOAD_BYTES` in `lib/NanoPbComm/src/Endpoint.h` (192; the host task holds up to four `Payload` copies, no `Frame`). Other edits: `BleServerTransport.h` and `.cpp` (`hostStackMinFree`, `hostStackSize`), `GaggiMateServer.h` (the two pass-throughs) and the `S` summary in `lib/GaggiMateController/src/GaggiMateController.cpp`.
- Controller send pump: `GaggiMateServer::init` in `lib/NanoPbComm/src/GaggiMateServer.cpp` registers its pump task with the endpoint (`setPumpTask`), as the display's client does. Before, every send ran the pump on the caller's stack, which put the whole path to the Bluetooth controller (1,888 bytes by the audit's count of the compiled frames, of about 2,520 usable) on the 3,072-byte thermocouple task at a trip, and on the heater and button tasks. Callers and the BLE host task now only enqueue and wake the pump task, so the host task's budget in the entry above is an over-estimate for the controller. Unacknowledged sends (`sendUnreliable`: sensor reports, scale, tank level) still encode and send on the caller's stack; the tank level input is the one 3,072-byte task that does so. The `S` summary prints the least free stack of the pump task and of the thermocouple, heater, button and tank level tasks: new `lib/GaggiMateController/src/peripherals/TaskStack.h` (`PERIPHERAL_TASK_STACK`, `taskStackMinFree`), edits in `GaggiMateServer.h` (`PUMP_TASK_STACK`, `pumpStackMinFree`, `pumpStackSize`), `TemperatureSensor.h`, `Max31855Thermocouple.h` and `.cpp`, `Heater.h` and `.cpp`, `DigitalInput.h` and `.cpp` (one accessor each, and the named stack size in `xTaskCreate`) and the summary in `GaggiMateController.cpp`. The dual boiler's thermistors do not report their task and show 0.
- Controller setpoint limit (spec `boiler-temperature-limits`): new `lib/GaggiMateController/src/peripherals/SetpointLimit.h` and `test/test_setpoint_limit/`. A setpoint that is not finite or is negative is 0; one above `MAX_BOILER_SETPOINT` (160 °C raw, the most the display sends; change it there) is held to it. Edit in `onBoilerControl` in `GaggiMateController.cpp` (one line).
- Controller error state: new `lib/GaggiMateController/src/ControllerFault.h` and `test/test_controller_fault/`. `errorState` is a `ControllerFault`, whose three transitions are atomic, so a ping or a ping timeout can no longer replace a thermal fault. Edits in `GaggiMateController.h` (the member) and `.cpp` (`handlePing`, `handlePingTimeout`, `thermalRunawayShutdown`, which now calls `stopOutputs`, and one line in `loop` that calls `stopOutputs` on every pass while a thermal fault is latched). An upstream line that assigns `errorState` will not compile after a rebase: give it a transition in `ControllerFault`.
- Thermocouple cycle (spec `boiler-telemetry`): `runThermocoupleCycle` in `ThermocoupleReadings.h` holds one cycle of the loop and reports a fault after the sample, so the shutdown runs in the cycle that trips; the filter starts from the first good sample. `Max31855Thermocouple.cpp`'s loop calls it. New `lib/GaggiMateController/src/peripherals/RepeatInterval.h` and `test/test_repeat_interval/`: the fault lines in the log (the thermocouple's, reworded to say whether the latch tripped or the sensor failed, and the main loop's `Error state`) are printed when the fault appears and then every 30 s. Edits in `Max31855Thermocouple.h` (two members) and `GaggiMateController.h` and `.cpp` (one member, one condition).
- Ping watchdog: new `lib/GaggiMateController/src/PingWatchdog.h` and `test/test_ping_watchdog/`. The watchdog works across the `millis()` wrap. Edits in `loop` and `handlePing` in `GaggiMateController.cpp`.
- Trip reason in reports (spec `boiler-telemetry`): `reportedTripReason` in `BoilerDiagnostics.h`; `TripRecord` is atomic. Edits in `sendSensorData` and the `S` summary in `GaggiMateController.cpp`.
- Late Wi-Fi join (spec `wifi-rejoin`): a display with stored credentials that misses the 10 s join window at boot tries the home network again every 30 s from setup access-point mode (not while a client is on the access point or an update runs), and on getting an address turns the access point and the captive DNS off and carries on as after a join at boot. New `src/display/core/WifiRejoin.h` (the rule), `src/display/core/ControllerWifiRejoin.cpp` (`Controller::retryHomeWifi` and `leaveAccessPoint`), `test/test_wifi_rejoin/` and `scripts/wifi_rejoin_simtest.py` (run by hand against the simulator, about three minutes, not by CI). Edits in `src/display/core/Controller.h` (the two declarations, `startTimeSync`, the `wifiRejoin` member) and `.cpp` (`startTimeSync` extracted from `setupWifi`, one line there that arms the rule, two calls in `loop`), and `src/display/plugins/WebUIPlugin.cpp` (the connect handler stops the captive DNS when the event says `AP=0`).
- Display hardening (specs `flight-recorder`, `boiler-telemetry`), all on the display. (1) The recorder checks each sync: `Sink::sync()` returns the bytes storage holds, which the plugin reads from `File::size()` after `File::flush()`, and the writer ends the record and logs `Flight record <n> is incomplete: <written> bytes written, <stored> reached storage` when that is not what it wrote. The framework gives no other sign: `VFSFileImpl::flush()` drops the results of `fflush` and `fsync` and nothing sets the write-error flag (`libraries/FS/src/vfs_api.cpp`, Arduino core 2.0.17), while `size()` calls `stat()`, which esp_littlefs (commit 41873c2) answers with `lfs_stat` from the file's directory entry, rewritten only when a sync commits. Recheck both if the platform is updated. (2) A sensor report whose diagnostics show a trip (`showsTrip` in `BoilerReport.h`: a trip reason, or fault value 4) is taken as the controller's error 4, so a lost Error frame cannot hide a trip. (3) A trip with no report from before it in the ring writes no record (`Recorder::trip`), so restarting the display while the controller stays tripped cannot prune the record of the trip itself. Not covered: a controller that restarts and trips again each time writes a record each time, and a stock controller, which sends no diagnostics, can still produce a record without history. (4) New `src/display/plugins/StackMonitorPlugin.{h,cpp}` logs `Stack min free: nimble_host <n>, GmDispatch <n>, FlightRecorder <n>` (bytes, least since boot, -1 for no such task) once a minute on the serial log. (5) A file in `/fr` counts as a record only when it starts with the format line (`holdsRecord`, `housekeeping` in `FlightRecorder.h`): a reset before a record's first sync leaves an empty file, which is deleted at the next start before anything is pruned and is neither listed nor served. The first sync is timed on the serial log: `Flight record <n>: first sync stored <bytes> bytes, <ms> ms after the trip`. Edits in `src/display/core/Controller.h` and `.cpp` (the `comms.onError` lambda's body is now `Controller::onControllerError`, which `BoilerTelemetryPlugin` also calls; registers `StackMonitorPlugin`) and the simulator's mock client and console (`controller trip`).
- Temporary steam cap (spec `boiler-temperature-limits`): `STEAM_TARGET_CAP` in `src/display/core/TemperatureLimits.h`, 145 °C as displayed. Raise it there. Edits in `src/display/core/Settings.h` and `.cpp` (the steam getter and setter) and `src/display/core/Controller.cpp` (the steam raise and lower handlers), all lines the fork had already changed.
- Autotune start check (spec `autotune-start-check`): the display refuses a PID autotune start while the boiler is heating (the heater on in the last 30 s, or the reading more than 1 °C above one 10 to 20 s earlier), answers every `req:autotune-start` with `res:autotune-start` (`success`, and `reason` `heating` or `busy`), and publishes its verdict as `ats` in the fast `/ws` status frame. The Calibration tab of the web UI shows that verdict and the reason for a refusal, where upstream always warns and shows a spinner for a dropped start. New `src/display/core/AutotuneStart.h` (the rule; change its numbers there) and `test/test_autotune_start/`; `web/src/utils/autotuneStart.js` (what the notice says, and the limit `AUTOTUNE_MAX_START_TEMP`, 50 °C as displayed, which is advice and refuses nothing), `web/src/components/AutotuneStartNotice.jsx` and `web/test/autotune-start.test.js`. Edits in `src/display/core/Controller.h` and `.cpp` (`autotune` returns what it did and asks the rule first; the `autotuneStart` member), `src/display/plugins/WebSocketHandler.cpp` (the answer in `handleAutotuneStart`), `src/display/plugins/BoilerTelemetryPlugin.cpp` (feeds the rule, adds `ats`), `web/src/pages/Settings/tabs/CalibrationTab.jsx` (the warning is now the component; one listener and one state for the answer), `web/src/services/ApiService.js` (one line in `_onStatus` keeps `ats` as `status.autotuneStart`) and the eight `web/src/locales/*/messages.po` (the warning's limit is a placeholder and its source is the component; six new messages).
- `platformio.ini`: the twenty-one new native suites are named in the comment above `[env:native]`, which also gains ArduinoJson (the client pairing suites read their vectors with it), nanopb and the two protocol definitions `test_sensor_data_compat` generates codecs from.
- Simulator: `sim/web/ESPAsyncWebServer.h` and `.cpp` (request headers, attributes and method names, middleware, query parameters and the decoded path on a WebSocket upgrade, the upgrade request on the connect event, closing one WebSocket, body handlers before middleware, no SIGPIPE, `GAGGIMATE_SIM_PORT`), `sim/platform/esp_system.h` and `esp_timer.h` (stubs the display code now needs), `sim/platform/Preferences.h` and `preferences_shim.cpp` (`g_simNvsFail`, writes that fail on request), `sim/platform/WiFi.h` (joins that get no address on request, the access point's client count, a count of joins) with `GAGGIMATE_SIM_WIFI_MISSES` in `sim/main.cpp`, new `sim/platform/mbedtls/md.h` (HMAC-SHA256) and `sim/SimConsole.{h,cpp}` with its `--console` flag in `sim/main.cpp`, `sim/comms/GaggiMateClient.h` and `.cpp` (the mock controller sends boiler diagnostics and raises an error on a console command), `sim/README.md`.
- Reproducible release (spec `reproducible-release`; "Rebuilding a release" below). Every build input is named by one exact version, the one the CI run that built `v1.10.0-fork6` resolved. Edits, versions only: `platformio.ini` (libraries; `native@1.2.1`; `esp-arduino-ble-scales` by the commit of its tag `v1.0.7`; a new `[pins]` section with the packages the `espressif32` platform names by range, referred to by `platform_packages` in `env:display` and `env:controller`), `lib/GaggiMateController/library.json` (with `PSM` by commit), `lib/NanoPbComm/library.json` and `lib/overrides/library.json`. After a rebase, `scripts/repro/check_pins.py` names every range that came back; give it the exact version again, or a newer one on purpose.
- Build time: `scripts/auto_firmware_version.py` takes `BUILD_TIMESTAMP` from `SOURCE_DATE_EPOCH` when it is set, and `scripts/build_webui.sh` calls new `scripts/repro/set_times.py`, which then gives the web assets and the seed profiles that time before gzip and mklittlefs record it. Unset, both are as upstream.
- `.github/workflows/build.yml`: the build job runs on `ubuntu-26.04` with Python 3.11.18 and Node 22.24.0, installs `scripts/repro/requirements.txt`, sets `SOURCE_DATE_EPOCH` to the tagged commit's time, and adds the three `*-firmware.elf` files to the release. `check.yml` and `ota-testbench.yml`: the PlatformIO install line only.
- `scripts/repro/` (new): `requirements.txt`, `check_pins.py`, `set_times.py`, `Dockerfile`, `release_build.sh`, `archive.sh`, `container.sh`, `archive_tree.py`, `compare_release.sh`, `README.md`. `.github/workflows/fork-rebuild.yml` (new): the offline rebuild.
- `FORK.md`, `AGENTS.md`, `CLAUDE.md`: guidance for people and agents working on the fork.
- `openspec/`, `.agents/skills/`, `.claude/skills/`: OpenSpec. `openspec/specs/` describes the behaviour the fork has changed; the skills are generated by `openspec init`.

New work should add files and touch as few upstream lines as possible. Keep each change a small commit that could be sent upstream by itself. If a change is useful to everyone, send it upstream and drop it here when it lands.

## CI

`fork-ci.yml` runs on every push and pull request to `downstream`: all native unit suites, the web lint and tests, cppcheck over the libraries, the check that every build input is pinned, and builds of `controller`, `display` and the desktop simulator. Upstream's `check.yml` (cppcheck over `src/`) and `ota-testbench.yml` also run. A red run after a rebase means the rebase broke something.

The same checks locally:

```shell
scripts/ota_testbench.sh                  # OTA suites, with the chaos server
pio test -e native -i "test_ota_*"        # every other suite
(cd web && npm ci && npm run lint:check && node --test "test/*.test.js")
pio run -e controller && pio run -e display && pio run -e display-sim
python3 scripts/repro/check_pins.py --self-test && python3 scripts/repro/check_pins.py
```

CI installs PlatformIO and every other Python package from `scripts/repro/requirements.txt`. A local `pio` of another version builds, but not the same bytes.

`fork-rebuild.yml` (about 20 minutes) runs on a release tag, by hand, and on a pull request that changes `scripts/repro/`: it makes the build archive, builds from it twice with the network off, and on a tag compares the result with the published release.

## Taking an upstream release

```shell
git fetch upstream --tags
git push origin upstream/master:master            # master stays a copy of upstream
git switch downstream
git rebase v1.11.0                                # the upstream release tag
# resolve conflicts, then run the checks above
git push --force-with-lease origin downstream
```

Rebase onto release tags, not onto `master`, unless you want upstream's unreleased work.

Before flashing anything after a rebase, compare `PROTOCOL_VERSION` in `lib/NanoPbComm/src/Protocol.h` with the version the machine runs. **If it changed, both boards must be updated together.** A display and controller on different protocol versions connect, show a mismatch on the standby screen and allow only a firmware update. Update both from the same release in one go, and do not close the machine until the mismatch screen is gone.

`build.yml` deletes the `nightly` and `db` tags before it reads the version, and fails if either is missing. Both came over when the fork was made; leave them in place.

## Cutting a release

A release is a `v*` tag on `downstream`. `build.yml` builds the three firmware targets and attaches them to a GitHub release for the tag. The display finds it through `releases/latest` and downloads `display-firmware.bin` and `board-firmware.bin` from it.

```shell
git switch downstream && git pull
git tag v1.10.0-fork1      # see "Version tags" below
git push origin v1.10.0-fork1
```

Then, in the web UI, check for updates. The update channel must be **stable**: the fork publishes no nightly release, so the nightly channel never finds anything.

The first fork build has to be flashed to the display over USB, because a display running upstream firmware checks upstream's releases. After that, updates come from here.

After the release is published, make its build archive and keep it (next section).

There is no rollback. A display image that fails to boot means opening the machine. Try a new build in the simulator first (`pio run -e display-sim -t run`).

## Rebuilding a release

A release can be built again later, with the network off, from its build archive: the image of the build machine, and every PlatformIO package, library, Python package and npm package the build downloaded, with SHA-256 sums. `scripts/repro/README.md` is the reference.

```shell
scripts/repro/archive.sh create v1.10.0-fork7       # network on; writes ~/.cache/gaggimate-build-archive/v1.10.0-fork7/
scripts/repro/archive.sh rebuild ~/.cache/gaggimate-build-archive/v1.10.0-fork7 /tmp/rebuilt    # network off
scripts/repro/compare_release.sh v1.10.0-fork7 /tmp/rebuilt/SHA256SUMS                           # against GitHub
```

- Make the archive when the release is cut, while the registries still serve everything. `~/.cache` is not a place to keep it: copy it somewhere that lasts (see the README), and rebuild from the copy once a year.
- A rebuild is the release, byte for byte, only on the release's host architecture, linux x86-64: the compiler packages for other hosts link different runtime libraries. On an Apple Silicon Mac the native archive (`linux-arm64`) builds the same source but not the same bytes, and x86-64 emulation crashed the compiler in tests. `fork-rebuild.yml` is the x86-64 proof.
- `display-filesystem.bin` is not the same bytes twice (mklittlefs writes the seed profiles in the order the build machine lists them), so a rebuild compares the files it holds. Every other file is the same bytes.
- Each release carries `board-firmware.elf`, `display-firmware.elf` and `display-headless-firmware.elf`. To turn a crash's addresses into lines: `xtensa-esp32s3-elf-addr2line -pfiaC -e display-firmware.elf <addresses>` (the tool is in `~/.platformio/packages/toolchain-xtensa-esp32s3/bin/`).
- The firmware's build time is the tagged commit's time, not the time CI ran.

## Version tags

Tag a fork release `v<upstream version>-fork<n>`: `v1.10.0-fork1`, `v1.10.0-fork2`, and after rebasing onto upstream 1.10.1, `v1.10.1-fork1`.

The display compares `major.minor.patch` as numbers. When those are equal, a version with a suffix after `-` sorts **above** the plain version, and two suffixes compare piece by piece with digit runs as numbers (`lib/OTA/src/semver_extensions.cpp`, `compare_prerelease` in `semver.c`). This is the reverse of standard semver, and upstream's nightly channel depends on it (`v1.10.0-23-gabc1234` must be newer than `v1.10.0`). So:

| Offered | Installed | Update? |
| --- | --- | --- |
| `1.10.0-fork1` | `1.10.0` (upstream) | yes |
| `1.10.0-fork2` | `1.10.0-fork1` | yes |
| `1.10.0-fork10` | `1.10.0-fork9` | yes |
| `1.10.1-fork1` | `1.10.0-fork9` | yes |
| `1.10.0-fork1` | `1.10.0-23-g37ae7f67` (untagged build) | yes |
| `1.10.0-fork1` | `1.10.0-fork1-3-gabc1234` (build past the tag) | no |
| `1.10.0-fork2` | `1.10.0-fork1-3-gabc1234` | yes |

A later upstream release (`1.10.1`, `1.11.0`) sorts above every fork release of an older base, so it is easy to see when the fork is behind.

The table is for the display. The controller is offered a release only when its `major.minor.patch` is newer than the controller's; the suffix is ignored on both sides (`lib/OTA/src/ControllerUpdatePolicy.h`). So `1.10.0-fork4` is not a controller update over `1.10.0` or over `1.10.0-fork1`, and updating the display to it leaves the controller alone, while `1.10.1-fork1` is offered to both boards. A fork release that changes controller code, or `PROTOCOL_VERSION`, without a newer upstream version is therefore not offered to the controller: change that rule first, or flash the controller over USB.

Rules for the suffix:

- No dots. The parser splits on `.` and drops everything after the third number's piece, so `-fork.2` equals `-fork.1`.
- Not the letters `tag`. The updater rewrites every `tag` in the release URL to `download`.
- A fourth number is ignored: `v1.10.0.1` equals `v1.10.0`.
