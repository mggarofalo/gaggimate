## Why

The display reports a controller update on every check, and will keep doing so for as long as the machine runs fork releases.

- Fork releases are tagged `v<upstream version>-fork<n>`, and the version comparison ranks a suffixed version above the plain one. That is what makes each fork release an update for the display.
- The same comparison is used for the controller. The controller in this machine runs stock `v1.10.0`, so `1.10.0-fork4 > 1.10.0` is true and `controllerUpdateAvailable` is always true. On hardware the log reads `Comparing versions 1.10.0-fork3 > 1.10.0`.
- So the update badge never clears. Worse, the web UI's "update" for the display (and "update all") asks `GitHubOTA::update()` for both boards, and the controller passes the same check there, so installing a fork release on the display also flashes the controller. A controller image that fails means opening the machine.

## What Changes

- A release is a controller update only when its upstream version (`major.minor.patch`) is newer than the controller's. A release that differs from the controller's version only in what follows the `-` (a fork release of the same upstream version) is never a controller update.
- The rule is one pure function in a new header, `lib/OTA/src/ControllerUpdatePolicy.h`, with a native test. `GitHubOTA` asks it in one place, which both the status flag (`controllerUpdateAvailable`) and `update()` use, so they cannot disagree.
- The display's own comparison is unchanged: every fork release is still offered to the display.

Runs on the display only (the display decides whether the controller is offered an update). `PROTOCOL_VERSION` does not change. No controller code changes, and nothing is flashed.

Out of scope:

- No new setting and no change to the web UI or the touch UI. They already show what the two flags say.
- The nightly channel. The fork publishes no nightly release.
- A controller whose version is not known yet (before it connects) still compares as `0.0.0`, as before, so a release is offered until the controller reports its version.

Consequence to know about: a fork release that changes controller code without a newer upstream version is not offered to the controller. That includes a fork-only change to `PROTOCOL_VERSION`. Such a release would need this rule changed first, or the controller flashed over USB. Taking a newer upstream release (`v1.10.1-fork1`) is offered to both boards as before.

Upstream candidate: no. Upstream's nightly channel depends on a suffixed version being newer for both boards.

## Capabilities

### New Capabilities

None.

### Modified Capabilities
- `release-channel`: which releases are offered to the controller; the existing version-ordering requirement is narrowed to the display.

## Impact

- New: `lib/OTA/src/ControllerUpdatePolicy.h`, `test/test_controller_update_policy/`.
- Edited upstream files: `lib/OTA/src/GitHubOTA.cpp` and `.h` (the four controller comparisons go through one private method), `platformio.ini` (the new suite in the comment above `[env:native]`).
- `FORK.md`: the new paths, and a line under "Version tags" on what the controller is offered.
