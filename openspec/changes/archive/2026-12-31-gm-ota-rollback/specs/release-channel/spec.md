## REMOVED Requirements

### Requirement: The controller is offered only a newer upstream version
**Reason**: The rule kept every fork-only controller change off the update path, so it had to be flashed over USB. It was made when the controller ran stock firmware and a failed controller image meant opening the machine. The controller now runs fork builds and reverts a failed image by itself (spec `image-rollback`).
**Migration**: Replaced by "The controller is offered fork releases once it runs a fork build". A controller on a stock build is treated as before.

## ADDED Requirements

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
