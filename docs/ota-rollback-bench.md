# Bench procedure: over-the-air rollback

This is the fork's procedure for proving spec `image-rollback` on the two boards: a firmware image that does not come up properly after an update is replaced by the previous one, and a good image confirms itself. Run it once before the first release that carries the change, and again after any rebase that touches the files listed for it in FORK.md.

Nothing here is automated, and nothing here runs in CI.

## Safety

- **Unplug the machine from the wall for every run in this document.** The controller is powered from USB. A wrong controller image can then switch the heater relay but not heat the boiler.
- Plug the machine in again only after the last run, with a confirmed good image on both boards (`Image: confirmed` on each).
- Every run ends with a way back that needs only USB: `pio run -e controller -t upload` or `pio run -e display -t upload` rewrites the bootloader, the partition table, the boot-selection sector and the first app slot.
- Never commit, tag or release a bad image. They are built in a scratch worktree and deleted afterwards.

## What you need

- Both boards on USB, and a serial monitor on each (`pio device monitor -p <port>`, 115200).
- `esptool.py` from PlatformIO: `pio pkg exec -p tool-esptoolpy -- esptool.py`. Below it is written `esptool`.
- `scripts/ota_bench_otadata.py`, which reads and stages the boot-selection sector. It only reads and writes files.
- For the display runs: Wi-Fi credentials already stored on the display, and internet access (the new image must complete an update check against GitHub).

Where things are in flash, on both boards unless noted:

| What | Offset | Size |
| --- | --- | --- |
| Boot-selection sector ("otadata") | `0xe000` | `0x2000` |
| App slot `app0` | `0x10000` | |
| App slot `app1`, controller | `0x340000` | |
| App slot `app1`, display | `0x650000` | |

### Reading the serial log

Every line this change logs carries the tag `[ImageRollback]`, for example:

```text
[  6021][I][GaggiMateControllerImage.cpp:31] beginImageSelfTest(): [ImageRollback] Image: pending (slot app1)
```

The tables below give the text after the tag. The first number is milliseconds since boot.

The bootloader prints nothing. What it did is read from the first `Image:` line of the image that boots next, and from a dump of the boot-selection sector:

```shell
esptool --port <port> read_flash 0xe000 0x2000 otadata.bin
python3 scripts/ota_bench_otadata.py show otadata.bin
```

`esptool` resets the board when it finishes, and any reset reverts a pending image. So take a dump only after a run's last serial line, never to look at an image while it is pending, and stage only from a board whose image is confirmed.

If a line scrolled past or the monitor was not attached yet:

- Controller: type `S` in the monitor. The summary has a line `Image: confirmed`, `pending` or `rolled-back`.
- Display: the System tab of the web UI, or the `displayImage` field of `res:ota-settings`. While an image is pending the display also logs a `Pending image:` line every 10 s.

## Building the images

Use a scratch worktree so the edits cannot be committed by accident:

```shell
git worktree add ../gm-bench <commit under test>
cd ../gm-bench
```

The **good image** is the commit under test, unchanged:

```shell
pio run -e controller && cp .pio/build/controller/firmware.bin ../bench-images/controller-good.bin
pio run -e display    && cp .pio/build/display/firmware.bin    ../bench-images/display-good.bin
```

Each **bad image** is the same commit with one edit. Make the edit, build, copy the binary, then `git checkout .` before the next one.

| Image | File | Edit |
| --- | --- | --- |
| Controller, panic in `setup()` | `lib/GaggiMateController/src/GaggiMateController.cpp` | after `delay(5000);` in `GaggiMateController::setup()` add `ESP_LOGE("BENCH", "bad image: panic in setup"); abort();` |
| Controller, Bluetooth never starts | `lib/NanoPbComm/src/ble/BleServerTransport.cpp` | first line of `BleServerTransport::init` : `ESP_LOGE("BENCH", "bad image: Bluetooth never starts"); return;` |
| Controller, hang | `lib/GaggiMateController/src/GaggiMateController.cpp` | after `delay(5000);` in `GaggiMateController::setup()` add `ESP_LOGE("BENCH", "bad image: hang in setup"); for (;;) delay(1000);` |
| Controller, hang after its tasks start (shows the limit) | same file | the same two statements, on the line before `beginImageSelfTest();` near the end of `setup()` |
| Display, panic in `setup()` | `src/display/main.cpp` | after `ImageRollbackPlugin::armDeadline();` add `delay(3000); ESP_LOGE("BENCH", "bad image: panic in setup"); abort();` |
| Display, Bluetooth never starts | `lib/NanoPbComm/src/ble/BleClientTransport.cpp` | first line of `BleClientTransport::scan` : `ESP_LOGE("BENCH", "bad image: Bluetooth never starts"); return;` |
| Display, hang | `src/display/main.cpp` | after `ImageRollbackPlugin::armDeadline();` add `ESP_LOGE("BENCH", "bad image: hang in setup"); for (;;) delay(1000);` |

When all runs are done: `cd .. && git worktree remove --force gm-bench && rm -r bench-images`.

## Two ways to deliver an image

### A. The shortcut: write the other slot over USB

This writes the image into the slot that is not running and marks it "new" in the boot-selection sector, which is the state the firmware's own update code leaves behind.

```shell
esptool --port <port> read_flash 0xe000 0x2000 otadata.bin
python3 scripts/ota_bench_otadata.py stage otadata.bin staged.bin   # says which slot: app0 or app1
esptool --port <port> write_flash <offset of that slot> <image>.bin 0xe000 staged.bin
```

`esptool` resets the board when it finishes, and the new image boots.

- **Faithful from the bootloader's first look onward**: new becomes pending, pending reverts at a reset, the firmware's self-test, confirmation, the deadline and the start-up guard are all the real thing.
- **Not exercised**: the download, the transfer between the boards, and the firmware's own writing of the image and of the "new" mark. So it cannot show that an image delivered by a real update boots as pending. Only B shows that.
- **One more difference on the display**: no update was started, so nothing recorded whether the controller was connected, and the new image does not require it.

### B. The real path: an update from a release

The display downloads `display-firmware.bin` and `board-firmware.bin` from the latest release of the repository named by `GM_RELEASE_REPO`. To use that path without publishing a broken release where the machine's own display could find it, use a **scratch repository**:

1. Create a public repository that is not the fork, for example `<you>/gaggimate-bench`. It needs no code.
2. In the scratch worktree, change `-DGM_RELEASE_REPO` in `platformio.ini` to it, build the good display image, and flash it to the bench display over USB (`pio run -e display -t upload`). From now on this display looks only at the scratch repository. Flash the good controller image over USB as well.
3. For each run, publish a release in the scratch repository with a tag above the boards' version (`v1.10.0-fork900`, then `fork901`, …), marked as the latest release, with the image under test attached as `display-firmware.bin` or `board-firmware.bin`. Attach the good image under the other name.
4. In the web UI, System tab: check for updates, then "Update Display" or "Update Controller".

Every display image delivered this way must also be built with the scratch `GM_RELEASE_REPO`, or its update check would look at the fork's releases.

When the runs are done, flash the display with a normal build over USB and delete the scratch repository.

### Which to use

Run everything once with A: it needs only USB and takes a few minutes per run. Then run **B1 to B4** below with B. Those are the runs that A cannot stand in for.

## Controller runs

The machine is unplugged from the wall. "Display on" means the bench display is powered, running the good image, and paired with this controller.

**Before every run**, return to the known state: `pio run -e controller -t upload` with the commit under test. Expect `Image: confirmed (slot app0)`. The slot names in the table assume it: the good image runs from `app0` and the image under test goes to `app1`.

| Run | Do | Pass | Fail |
| --- | --- | --- | --- |
| **C1 Good image confirms** | Display on. Deliver `controller-good.bin` (A). | `Image: pending (slot app1)`, then `Pending image: waiting for the display (0 of 30 s)` until the display connects, then about 30 s later `Image confirmed after a 30 s session with the display (sensor …, BLE host stack min free N of 8192)`. Reset the board: `Image: confirmed (slot app1)`. Write down N and the time of `Initialization done`. | No `Image: pending` (the image was confirmed at boot). `Image confirmed` sooner than 30 s after the display connected. No `Image confirmed` within 2 minutes of the display connecting. |
| **C2 Power cut while pending** | Display **off**. Deliver the good image (A). Wait for `Image: pending`, then pull the controller's USB cable and plug it in again. | `Image: confirmed, last update rolled back (slot app0)`. The sector dump shows `app1 … aborted`. With the display on again, its System tab says the last controller update was rolled back. | `Image: pending` or `Image: confirmed (slot app1)` after the power cut. |
| **C3 No display: keeps running, never reverts itself** | Display **off**. Deliver the good image (A). Leave it 5 minutes. | `Pending image: waiting for the display (0 of 30 s)` every 10 s, and nothing else: no restart, no `Image confirmed`. `S` shows `Image: pending`. Then reset: `Image: confirmed, last update rolled back`. | A restart by itself, or `Image confirmed`. |
| **C4 Panic in `setup()`** | Deliver the panic image (A). | `bad image: panic in setup`, a panic dump, one restart, then `Image: confirmed, last update rolled back (slot app0)`. The dump shows `app1 … aborted`. | The `bad image` line more than once (a boot loop: the image was confirmed). Recover with a USB upload. |
| **C5 Bluetooth never starts** | Display on. Deliver the no-Bluetooth image (A). Leave it 2 minutes. | `bad image: Bluetooth never starts`, `Image: pending`, then `Pending image: waiting for the display` every 10 s, and no restart. The display shows "Waiting for controller". Then pull and replug USB: `Image: confirmed, last update rolled back`, and the display reconnects. | `Image confirmed`. A restart by itself. |
| **C6 Hang in `setup()`** | Deliver the hang image (A). | `bad image: hang in setup`, then at about 60 s after boot `Pending image did not finish start-up in 60 s: reverting to the previous image`, a restart, and `Image: confirmed, last update rolled back (slot app0)`. The dump shows `app1 … invalid`. | No restart after 90 s. |
| **C7 Hang after the tasks start (the stated limit)** | Deliver that image (A). Leave it 3 minutes. | `bad image: hang in setup` and then nothing: no restart, because the guard was cancelled before the temperature and heater tasks started. Pull and replug USB: `Image: confirmed, last update rolled back`. | A restart by itself after the `bad image` line would mean the guard can act while thermal tasks exist. |
| **C8 Refusal** | Needs B and a newer release in the scratch repository. Display on. After C1's `Image: pending` and before `Image confirmed`, press "Update Controller". | Controller: `Update aborted: Running image is not confirmed yet`. Display: `Controller update failed`. | `Receiving … bytes` on the controller. |

C8 is hard to time, since the window is 30 s. To hold it open, build the good image with `CONTROLLER_HOLD_MS` in `lib/ImageRollback/src/ImageConfirmation.h` set to `600000` for this run only.

## Display runs

The machine is unplugged from the wall. **Before every run**, return to the known state: `pio run -e display -t upload` with the commit under test. Expect `Image: confirmed (slot app0)`. The slot names in the table assume it.

| Run | Do | Pass | Fail |
| --- | --- | --- | --- |
| **D1 Good image confirms** | Deliver `display-good.bin` (A). | `Image: pending (slot app1)`, `Pending image: confirmed after an update check, with Wi-Fi, held 60 s; reverts itself 300 s after start-up`, then every 10 s `Pending image: no Wi-Fi address`, `no update check succeeded` or `not healthy for long enough (held N of 60 s, …)`, then `Image confirmed T s after start-up: update check ok, Wi-Fi up, tasks running, controller not required, held 60 s`. Write down T; it should be under 150. The System tab shows the "still checking itself" notice with the three update buttons disabled, and then no notice. | No `Image: pending`. No `Image confirmed` within 300 s, followed by a revert (then read the reason the restored image logs). |
| **D2 Refusal** | During D1, before `Image confirmed`, send `{"tp":"req:ota-start","cp":"display"}` on the display's `/ws` socket (the buttons are disabled, so this takes a WebSocket client; "Require pairing" must be off, or the display drops the message before it gets there). | `Update refused: the running image is not confirmed yet`, and an `evt:ota-progress` frame with `phase` 5. | Any download starting. |
| **D3 Power cut while pending** | Deliver the good image (A). After `Image: pending`, cut the display's power for a few seconds. | `Image: confirmed, last update rolled back (slot app0)`. The System tab says the last display update was rolled back because the new firmware restarted before it had confirmed itself. The dump shows `app1 … aborted`. | `Image: pending` or `Image: confirmed (slot app1)`. |
| **D4 Panic in `setup()`** | Deliver the panic image (A). | `bad image: panic in setup`, a panic dump, one restart, then `Image: confirmed, last update rolled back (slot app0)`. | The `bad image` line more than once. Recover with a USB upload. |
| **D5 Hang in `setup()`** | Deliver the hang image (A). Wait 5 minutes. | `bad image: hang in setup`, then at 300 s `Pending image not confirmed after 300 s (start-up did not finish): reverting to the previous image`, a restart, `Image: confirmed, last update rolled back (slot app0)` and `The last update reverted itself: start-up did not finish`. The System tab gives that reason. The dump shows `app1 … invalid`. | No restart after 330 s. |
| **D6 No network** | Switch the access point off, or move the display out of range. Deliver the good image (A). | `Pending image: no Wi-Fi address (…)` every 10 s, then at 300 s the revert with `(no Wi-Fi address)`. The restored image logs `The last update reverted itself: no Wi-Fi address`. | `Image confirmed`. |

## Runs that need the real path (B)

| Run | Do | Pass | Fail |
| --- | --- | --- | --- |
| **B1 Good display image over the air** | Controller connected. Release the good display image; "Update Display". | After the restart: `Image: pending`, the `Pending image: confirmed after an update check, with Wi-Fi and the controller, …` line, and `Image confirmed … controller connected …`. | `Image: confirmed` as the first line after the update: the firmware's update code did not leave the image pending, and nothing in this change protects an update. |
| **B2 Good controller image over the air** | Release the good controller image; "Update Controller". | Controller after its restart: `Image: pending`, then `Image confirmed` 30 s after the display is back. | `Image: confirmed` as the first line after the update. |
| **B3 Display image that cannot reach the controller** | Controller connected when the update starts. Release the display no-Bluetooth image; "Update Display". | `Pending image: … with Wi-Fi and the controller …`, then `Pending image: no controller (…)` every 10 s, then at 300 s the revert with `(no controller)`. The restored image reconnects to the controller and its System tab says the update was rolled back because it did not connect to the controller. | `Image confirmed … controller not required`. |
| **B4 Bad controller image over the air** | Release the controller panic image; "Update Controller". | The controller restarts twice and logs `Image: confirmed, last update rolled back`. The display's System tab shows the old controller version, the rollback notice, and the update still offered. | A boot loop on the controller. Recover with a USB upload. |

Repeat B2 over UART if a display is ever wired to the controller: that receiver uses a different writer (Arduino's `Update`).

## What to write down

For each run: pass or fail, and for a fail the serial log and the sector dump. From C1, the stack figure and the time of `Initialization done`. From D1, the time to confirm. Those three numbers are the ones the design could only estimate.
