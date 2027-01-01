# image-rollback Specification

## Purpose

Defines what each board does with a firmware image after an update: when it confirms the image, when the image is replaced by the previous one, what is refused while an image is unconfirmed, and how a rollback is reported. Both boards have two app slots and a bootloader that reverts an unconfirmed image at the next reset; this spec is the firmware's side of that. It catches an image that does not start or cannot reach what it needs, not one that runs and misbehaves. FORK.md ("What happens when a new image does not come up") is the operating guide and `docs/ota-rollback-bench.md` the procedure that proves it on the boards.

## Requirements

### Requirement: The firmware confirms an updated image, not the boot code
Both boards SHALL override the Arduino core's `verifyRollbackLater()`, so an image booting for the first time after an update stays *pending* until the firmware confirms it. The bootloader replaces a pending image with the previous one at any reset that comes first. An image that is not pending SHALL NOT be tested. Each board SHALL log its image state on the serial port.

#### Scenario: Image written by an update
- **WHEN** a board boots an image for the first time after an update wrote it
- **THEN** the image is pending, and the log reads `Image: pending`

#### Scenario: Image flashed over USB
- **WHEN** a board boots an image written over USB with a fresh boot-selection sector
- **THEN** the image is not pending, no self-test runs, and the log reads `Image: confirmed`

#### Scenario: Reset before confirmation
- **WHEN** a pending image is reset before it is confirmed
- **THEN** the previous image boots, and its log reads `Image: confirmed, last update rolled back`

### Requirement: The controller confirms after a sustained session with its display
The controller SHALL confirm a pending image from its main loop once its boiler temperature sensor has produced a reading or a fault and a session with the display has been alive for 30 s without a break. A session is alive when a message from the display has been handled over the current link and the last one is at most 6 s old. A link that drops ends the session. The controller SHALL log `Image confirmed`.

#### Scenario: Display connects and stays
- **WHEN** a pending controller image has a sensor reading and the display has been sending messages for 30 s over one link
- **THEN** the image is confirmed

#### Scenario: Crash shortly after the display connects
- **WHEN** a pending controller image crashes one second after the display's first message
- **THEN** it was not confirmed, and the previous image boots

#### Scenario: Link drops during the hold
- **WHEN** the link drops 20 s into a session and the display reconnects
- **THEN** the 30 s are counted again from the first message over the new link

### Requirement: The controller never reverts for want of a display
The controller SHALL NOT restart or revert itself because no display is found or because a session ends. It SHALL keep running the pending image, which the bootloader replaces at the next reset.

#### Scenario: No display
- **WHEN** a pending controller image never hears from a display
- **THEN** it keeps running unconfirmed, with the ping watchdog and every shutdown path working as on a confirmed image, and the previous image boots at the next reset

#### Scenario: Bluetooth never starts
- **WHEN** a pending controller image cannot bring up its link to the display
- **THEN** it is never confirmed, and the previous image boots at the next power cycle

### Requirement: A pending controller image that does not finish start-up reverts
A pending controller image that has not reached the point in `setup()` just before it starts its temperature sensor and heater tasks within 60 s of `setup()` beginning SHALL revert to the previous image and restart. The guard SHALL be cancelled at that point, so it can never act once a temperature or heater task exists, and SHALL never be armed for an image that is not pending.

#### Scenario: Hang in start-up
- **WHEN** a pending controller image hangs in `setup()` before its temperature and heater tasks are started
- **THEN** 60 s after `setup()` began the log reads `Pending image did not finish start-up`, and the previous image boots

#### Scenario: Normal start-up
- **WHEN** a pending controller image reaches the start of its temperature and heater tasks
- **THEN** the guard is cancelled and cannot restart the board

#### Scenario: Confirmed image
- **WHEN** a confirmed controller image hangs in `setup()`
- **THEN** nothing restarts it, as before

### Requirement: The image state never changes how the controller controls or protects the boiler
Heater control, the over-temperature latch, the ping watchdog and every path that stops the outputs SHALL NOT read the image state and SHALL run the same code while an image is pending as when it is confirmed. The self-test SHALL only read values the firmware already keeps; it SHALL NOT delay, gate or trigger any of them. Confirming an image writes the boot-selection sector once; the controller SHALL do that from its main loop, as it does other settings writes.

#### Scenario: Over-temperature while pending
- **WHEN** the boiler passes the over-temperature limit while the controller image is pending
- **THEN** the latch trips and the outputs stop in the same cycle as on a confirmed image

#### Scenario: Display goes silent while pending
- **WHEN** the display stops sending while the controller image is pending
- **THEN** the ping watchdog stops the outputs after the same time as on a confirmed image

### Requirement: The display confirms when it has shown it can be updated again
The display SHALL confirm a pending image once all of these have held for 60 s without a break: an update check against the release repository has succeeded since boot; the Wi-Fi station has an address; its logic task and, with a panel, its UI tasks are running; and the controller is connected, if it was connected when the update that wrote this image began. The display SHALL log `Image confirmed`.

#### Scenario: Good image on the machine
- **WHEN** a pending display image joins Wi-Fi, completes an update check, and stays connected to the controller for 60 s
- **THEN** the image is confirmed

#### Scenario: Update started with no controller
- **WHEN** an update is started on a display that has no controller connected, and the new image completes an update check with Wi-Fi up and its tasks running for 60 s
- **THEN** the image is confirmed without a controller

#### Scenario: New image cannot reach the controller
- **WHEN** the controller was connected when the update began and the new image never connects to it
- **THEN** the image is not confirmed

#### Scenario: Update check cannot succeed
- **WHEN** a pending display image cannot complete an update check (no network, or TLS fails)
- **THEN** the image is not confirmed

### Requirement: A pending display checks for updates at once
While its image is pending the display SHALL run its update check every 30 s instead of every 30 minutes, and SHALL log every 10 s what it is still waiting for. Once the image is confirmed the check returns to its usual interval.

#### Scenario: First check after an update
- **WHEN** a pending display image has started its web server
- **THEN** an update check runs within 30 s, and again every 30 s until the image is confirmed

#### Scenario: Confirmed image
- **WHEN** the display's image is not pending
- **THEN** the update check runs every 30 minutes, as before

### Requirement: A display image not confirmed in five minutes reverts
A pending display image not confirmed within 5 minutes of `setup()` beginning SHALL mark itself invalid and restart into the previous image. The deadline SHALL be armed first thing in `setup()` and run apart from the main loop, so it also ends an image that hangs. Before reverting, the display SHALL store which condition was unmet. The deadline SHALL never be armed for an image that is not pending.

#### Scenario: Hang in start-up
- **WHEN** a pending display image hangs in `setup()`
- **THEN** after 5 minutes the previous image boots and reports that start-up did not finish

#### Scenario: No update check in time
- **WHEN** a pending display image runs for 5 minutes without a successful update check
- **THEN** the log reads `Pending image not confirmed after 300 s (no update check succeeded)`, and the previous image boots and reports that reason

#### Scenario: Panic in start-up
- **WHEN** a pending display image panics in `setup()`
- **THEN** the previous image boots at once, with no reason stored

### Requirement: A second update is refused while an image is pending
The display SHALL refuse to start an update of either board while its own image is pending. The controller SHALL refuse to begin receiving an image, over Bluetooth and over UART, while its own image is pending. A refused update SHALL change nothing on either board, and the refusal SHALL be logged.

#### Scenario: Update requested on a pending display
- **WHEN** an update is requested while the display's image is pending
- **THEN** no download starts, the web UI is told the update failed, and the log reads `Update refused`

#### Scenario: Image offered to a pending controller over Bluetooth
- **WHEN** a display starts a transfer to a controller whose image is pending
- **THEN** the controller answers with a failure and its other app slot is not written

#### Scenario: Image offered to a pending controller over UART
- **WHEN** a transfer is begun over UART to a controller whose image is pending
- **THEN** the controller answers that the update could not begin and its other app slot is not written

### Requirement: The controller reports its image state
The controller SHALL report its image state in `SystemInfo.image_state`: confirmed, pending, or rolled back, which means it runs a confirmed image and its last update was rolled back. `PROTOCOL_VERSION` SHALL NOT change for this. The display SHALL treat a controller that sends no value as unknown.

#### Scenario: Controller update rolled back
- **WHEN** the controller boots its previous image after an update and the display connects
- **THEN** the display reads the controller's image state as rolled back

#### Scenario: Stock controller
- **WHEN** the controller runs firmware without the field
- **THEN** the display reads the controller's image state as unknown

#### Scenario: Stock display
- **WHEN** a display without this change receives `SystemInfo` with the field
- **THEN** it skips the field and reads the rest as before

### Requirement: The display publishes both image states
The display SHALL publish in `res:ota-settings` its own image state as `displayImage` and the controller's as `controllerImage`, each one of `confirmed`, `pending`, `rolled-back` or `unknown`, and, after a rollback the display decided itself, the unmet condition as `displayRevertReason`. A rolled-back state holds until a later update replaces the failed image.

#### Scenario: Display update rolled back at the deadline
- **WHEN** a display update was reverted because no update check succeeded
- **THEN** `displayImage` is `rolled-back` and `displayRevertReason` is `update-check`

#### Scenario: Display update rolled back by a reset
- **WHEN** a pending display image was reset before it was confirmed
- **THEN** `displayImage` is `rolled-back` and there is no `displayRevertReason`

#### Scenario: A later update succeeds
- **WHEN** an update is installed and confirmed after a rollback
- **THEN** `displayImage` is `confirmed`

### Requirement: The web UI says when an update was rolled back
The web UI's System tab SHALL say when the last update of either board was rolled back, naming the version now running and the reason when there is one. While the display's image is pending it SHALL say so and disable the update buttons. It SHALL show nothing for a state of `confirmed` or `unknown`.

#### Scenario: Display rolled back with a reason
- **WHEN** `displayImage` is `rolled-back` and `displayRevertReason` is `update-check`
- **THEN** the System tab says the display update was rolled back because the new firmware could not check for updates

#### Scenario: Controller rolled back
- **WHEN** `controllerImage` is `rolled-back`
- **THEN** the System tab says the controller update was rolled back and names the controller's version

#### Scenario: Display pending
- **WHEN** `displayImage` is `pending`
- **THEN** the System tab says the new firmware is still checking itself, and the three update buttons are disabled

#### Scenario: Nothing to report
- **WHEN** both states are `confirmed` or `unknown`
- **THEN** the System tab shows no notice
