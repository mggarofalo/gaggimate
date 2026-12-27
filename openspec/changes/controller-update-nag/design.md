## Context

`GitHubOTA` holds three parsed versions: the display's, the controller's and the latest release's. It compares the latest with the controller's in four places with `update_required` (`lib/OTA/src/common.cpp`): twice in `checkForUpdates`, once in `setControllerVersion` (all three set `_controller_update_required`, which the web UI reads as `controllerUpdateAvailable`), and once in `update()`, which decides whether to flash. `update_required` is the full comparison, in which `1.10.0-fork4` is newer than `1.10.0`.

`WebUIPlugin` calls `update(component != "display", component != "controller", …)`, so a display update and "update all" both ask for the controller too, and only the comparison inside `update()` stops a controller flash.

## Decisions

**Compare `major.minor.patch` only for the controller.** `controller_update::required(latest, installed)` is true when the latest release's three numbers are greater than the controller's, and ignores the suffix on both sides. Alternative: strip only a `-fork<n>` suffix and compare the rest in full. That needs a parser for the suffix and still has to decide what a nightly-style suffix on the controller means; three integers are enough for a fork that publishes only `v<upstream>-fork<n>`.

**One private method in `GitHubOTA`.** `controllerUpdateRequired()` replaces the four comparisons. The first commit introduces it with the old comparison (behaviour unchanged); the second changes its body to call the policy header. The status flag and `update()` then share one answer.

**The rule lives in a header with no Arduino types.** `ControllerUpdatePolicy.h` needs only the `semver_t` struct from `semver.h`, so the native suite includes it directly. The tests build `semver_t` values by hand, because `from_string` sits in a file that needs Arduino's `String`.

**Unknown controller version keeps the current behaviour.** Before the controller reports its version, `GitHubOTA` holds `0.0.0` for it, and any real release is newer. The rule does not special-case it: the flag turns true until `controller:ready` sets the real version. Suppressing it would also hide the update from a controller that connects with a protocol mismatch if it ever failed to report a version, and that update is the only way out of the mismatch screen.

**No escape hatch for fork-only controller changes.** The fork has made none, and the controller in this machine is not being flashed. If one is ever needed, this rule is the one place to change.

## Upstream files edited

- `lib/OTA/src/GitHubOTA.cpp`: the four comparisons are there; each becomes a call to the method.
- `lib/OTA/src/GitHubOTA.h`: the method's declaration, one line.
- `platformio.ini`: the comment that lists native suites.

## Risks

- A later upstream release that adds a fifth controller comparison in `GitHubOTA.cpp` would bring the old behaviour back at that site. The rebase conflict in the four edited lines is the prompt to look.
- A fork release that changes `PROTOCOL_VERSION` without a newer upstream version would leave the controller with no offered update. Stated in the proposal and in FORK.md.
