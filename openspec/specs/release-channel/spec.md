# release-channel Specification

## Purpose

Defines where a fork build looks for firmware updates and how fork releases are versioned. Upstream builds update from jniebuhr/gaggimate; this fork's builds update from mggarofalo/gaggimate. FORK.md ("Cutting a release", "Version tags") is the operating guide; this spec states the behaviour it relies on.

## Requirements

### Requirement: The release repository is a build flag
The display SHALL check for and download updates from the GitHub releases of the repository named by the `GM_RELEASE_REPO` build flag. Without the flag it SHALL use `jniebuhr/gaggimate`. This fork's `platformio.ini` SHALL set it to `mggarofalo/gaggimate`.

#### Scenario: Fork build checks for updates
- **WHEN** a display built from `downstream` checks for updates
- **THEN** it reads `https://github.com/mggarofalo/gaggimate/releases/latest`

#### Scenario: Build without the flag
- **WHEN** the firmware is built without `GM_RELEASE_REPO`
- **THEN** it reads upstream's releases, as before

### Requirement: A fork release is a tag on downstream
Pushing a `v*` tag SHALL build the display, controller and headless firmware and attach them to a GitHub release for that tag. Workflow steps that need upstream's update server, signing key or gh-pages SHALL run only in `jniebuhr/gaggimate`.

#### Scenario: Tag pushed to the fork
- **WHEN** `v1.10.0-fork1` is pushed to the fork
- **THEN** a release with `display-firmware.bin` and `board-firmware.bin` is published and no upstream-only step runs

### Requirement: Fork versions sort above their upstream base
Fork releases SHALL be tagged `v<upstream version>-fork<n>`, with no dot in the suffix and without the letters `tag`. The display's version comparison ranks a suffixed version above the plain one and compares digit runs as numbers, so each fork release is offered to the display as an update over its upstream base and over earlier fork releases of that base. The controller is covered by its own requirement.

#### Scenario: Over the upstream base
- **WHEN** the display runs `1.10.0` and `1.10.0-fork1` is the latest release
- **THEN** a display update is offered

#### Scenario: Two-digit fork number
- **WHEN** the display runs `1.10.0-fork9` and `1.10.0-fork10` is the latest release
- **THEN** a display update is offered

#### Scenario: Build past the tag
- **WHEN** the display runs `1.10.0-fork1-3-gabc1234` and `1.10.0-fork1` is the latest release
- **THEN** no display update is offered

### Requirement: Only the stable channel finds fork releases
The fork SHALL publish no nightly release, so a display on the nightly channel finds no update.

#### Scenario: Nightly channel
- **WHEN** the update channel is nightly
- **THEN** no fork update is found

### Requirement: The web UI's release notes follow the release repository
The release-notes panel in the web UI SHALL read releases and commits from the repository named by `GM_RELEASE_REPO` in `platformio.ini`, so the notes shown are for the release the display would install. Without the flag it SHALL read `jniebuhr/gaggimate`.

#### Scenario: Fork build shows the fork's notes
- **WHEN** the release notes are opened in a web UI built from `downstream`
- **THEN** it requests `https://api.github.com/repos/mggarofalo/gaggimate/releases/latest`

#### Scenario: Build without the flag
- **WHEN** the web UI is built from a `platformio.ini` without `GM_RELEASE_REPO`
- **THEN** the release notes are read from `jniebuhr/gaggimate`, as before

### Requirement: The controller is offered fork releases once it runs a fork build
When the controller's version has a suffix that starts with `fork`, the display SHALL treat a release as a controller update when the full version comparison ranks it above the controller's version, as for the display. For any other controller it SHALL compare `major.minor.patch` only, ignoring suffixes. The reported status and the decision to flash SHALL agree. A release stays offered after an update to it was rolled back. The rule is in `lib/OTA/src/ControllerUpdatePolicy.h`.

#### Scenario: Fork controller, later fork release
- **WHEN** the controller runs `1.10.0-fork6` and `1.10.0-fork7` is the latest release
- **THEN** a controller update is reported, and an update of both boards flashes the controller

#### Scenario: Fork controller on the latest release
- **WHEN** the controller runs `1.10.0-fork7` and `1.10.0-fork7` is the latest release
- **THEN** no controller update is reported

#### Scenario: Fork controller built past its tag
- **WHEN** the controller runs `1.10.0-fork6-3-gabc1234`
- **THEN** `1.10.0-fork6` is not a controller update and `1.10.0-fork7` is

#### Scenario: Two-digit fork number
- **WHEN** the controller runs `1.10.0-fork9` and `1.10.0-fork10` is the latest release
- **THEN** a controller update is reported

#### Scenario: Stock controller, fork release of its version
- **WHEN** the controller runs `1.10.0` and `1.10.0-fork7` is the latest release
- **THEN** no controller update is reported, and an update of both boards does not flash the controller

#### Scenario: Untagged upstream build
- **WHEN** the controller runs `1.10.0-23-g37ae7f67` and `1.10.0-fork7` is the latest release
- **THEN** no controller update is reported

#### Scenario: Newer upstream version
- **WHEN** the controller runs `1.10.0` or `1.10.0-fork6` and `1.10.1-fork1` is the latest release
- **THEN** a controller update is reported

#### Scenario: Controller version not known yet
- **WHEN** the controller has not reported a version and `1.10.0-fork7` is the latest release
- **THEN** a controller update is reported until the controller reports its version, as before

#### Scenario: After a rollback
- **WHEN** the controller runs `1.10.0-fork6` again after an update to `1.10.0-fork7` was rolled back
- **THEN** `1.10.0-fork7` is still reported as a controller update
