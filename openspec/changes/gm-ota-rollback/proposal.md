## Why

A firmware image that does not come up properly stays on the board. A bad display image means a laptop at the machine; a bad controller image means opening the machine.

Both boards already have what rollback needs, and the firmware switches it off:

- Each board has two app slots and a bootloader built with rollback on. I compared the bootloader and partition table read back from both boards with the ones the build uses (2027-01-01): they are identical.
- A newly written image boots once as *pending*. Unless the firmware confirms it, any later reset boots the previous image again.
- The Arduino core confirms every image before `setup()` runs, unless the firmware overrides the weak function `verifyRollbackLater()` (`cores/esp32/esp32-hal-misc.c`, core 2.0.17). This firmware does not, so every image is confirmed the moment it boots and rollback never happens.

This is step 2 of the plan in the `gm-idf-migration` report. It makes every later step safer, ordinary fork releases included.

## What Changes

Runs on both boards. `PROTOCOL_VERSION` stays 16: the controller's report of its image state is one new optional field in `SystemInfo`, which stock firmware skips.

- **Both boards** override `verifyRollbackLater()` and confirm a pending image only after a self-test. The self-test only reads what the firmware did anyway. An image that was not delivered by an update (flashed over USB, or already confirmed) is not tested at all.
- **Controller** confirms once the boiler's temperature sensor has produced a reading or a fault and a session with the display has lasted 30 s without a break. It never reverts itself because the display is missing: it keeps running, and the unconfirmed image is replaced at the next reset. Heater control, the over-temperature latch and every shutdown path do not read the image state.
- **Controller start-up guard.** A pending controller image that has not reached the point where it starts its temperature and heater tasks within 60 s of `setup()` beginning is reverted. This is an exception to "the controller never reverts itself on a timer"; the design says why it is sound and what bounds it.
- **Display** confirms once an update check against the release repository has succeeded, Wi-Fi has an address, its tasks are running and (if the controller was connected when the update began) the controller is connected, all held for 60 s. While pending it runs the update check every 30 s instead of every 30 minutes. A display image not confirmed within 5 minutes of `setup()` beginning reverts itself.
- **A second update is refused while an image is pending**, on the display for either board and on the controller in both of its receivers (Bluetooth and UART).
- **The user is told.** The display's status frame (`res:ota-settings`) gains `displayImage`, `displayRevertReason` and `controllerImage`. The web UI's System tab says when the last update of either board was rolled back, and why when the display knows. Both boards log the image state and every decision on the serial port.
- **Controller updates: fork releases are offered to a controller that runs a fork build.** Today the controller is offered a release only when `major.minor.patch` is newer, so a fork-only controller change, this one included, can only be delivered over USB. With the change, a controller whose version has a `fork` suffix is offered any release the full comparison ranks above its own, as the display is. A controller on a stock build keeps today's rule.

Out of scope:

- The touch screen. Its files (`src/display/ui/default/`) are being changed on another branch; the notice is in the web UI, the status frame and the serial log. A notice on the touch screen is a small follow-up once that branch has merged.
- The bridge. It can already tell from the versions and reset reasons it records; the new status fields are there when it wants them.
- The bootloader, the partition tables and anti-rollback (refusing older versions). None changes.
- A watchdog for a controller that hangs after its temperature and heater tasks exist. Adding one would change how a confirmed image behaves.
- Telling the user which release was rolled back. The image's description holds no release name (it is a constant of the prebuilt Arduino libraries), so the notice names the version that is running.

How the controller part is tested without the machine: the rule is in headers with no Arduino types and has a native suite; the ESP-IDF calls are in one small file; and the bench procedure in the design (three deliberately bad images for each board, a power cut while pending, a good image) runs on the bench boards with the machine unplugged from the wall.

Upstream candidate: the confirmation hook and the refusal of a second update, yes, as a separate proposal; the version rule and the web notice, no.

## Capabilities

### New Capabilities
- `image-rollback`: when each board confirms a firmware image after an update, when it reverts, what it refuses while an image is pending, and how a rollback is reported.

### Modified Capabilities
- `release-channel`: which releases are offered to the controller.

## Impact

- New: `lib/ImageRollback/` (`ImageConfirmation.h`, the rules; `RunningImage.h` and `.cpp`, the ESP-IDF calls), `src/display/plugins/ImageRollbackPlugin.{h,cpp}`, `sim/platform/running_image_sim.cpp`, `web/src/utils/imageState.js`, `web/src/components/UpdateNotice.jsx`, `test/test_image_confirmation/`, `web/test/image-state.test.js`.
- Edited fork files: `lib/OTA/src/ControllerUpdatePolicy.h`, `test/test_controller_update_policy/`.
- Edited upstream files (each listed with its reason in the design): `src/controller/main.cpp`, `src/display/main.cpp`, `lib/GaggiMateController/src/GaggiMateController.{h,cpp}`, `lib/NanoPbComm/proto/gaggimate.proto`, `lib/NanoPbComm/src/GaggiMateServer.{h,cpp}`, `GaggiMateClient.{h,cpp}`, `ble/BleOtaReceiver.cpp`, `uart/UartOtaReceiver.cpp`, `src/display/core/Controller.cpp`, `src/display/plugins/WebUIPlugin.cpp`, `web/src/pages/Settings/tabs/SystemTab.jsx`, `sim/comms/GaggiMateClient.h`, `platformio.ini`.
- `FORK.md`, `AGENTS.md` and `openspec/config.yaml` stop saying there is no rollback.
- Nothing is flashed by this change. Until the bench procedure has run, rollback is unproven on the boards; the design lists what is unverified.
