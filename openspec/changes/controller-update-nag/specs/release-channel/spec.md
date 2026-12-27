## MODIFIED Requirements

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

## ADDED Requirements

### Requirement: The controller is offered only a newer upstream version
The display SHALL treat a release as a controller update only when the release's `major.minor.patch` is greater than the controller's, ignoring any suffix after `-` on either version. The answer SHALL be the same for the reported status (`controllerUpdateAvailable`) and for the decision to flash the controller during an update. The rule is in `lib/OTA/src/ControllerUpdatePolicy.h`.

#### Scenario: Fork release of the controller's upstream version
- **WHEN** the controller runs `1.10.0` and `1.10.0-fork4` is the latest release
- **THEN** no controller update is reported

#### Scenario: Display update does not flash the controller
- **WHEN** the controller runs `1.10.0`, `1.10.0-fork4` is the latest release, and an update of both boards is started
- **THEN** the display is updated and the controller is not flashed

#### Scenario: Newer upstream version
- **WHEN** the controller runs `1.10.0` and `1.10.1-fork1` is the latest release
- **THEN** a controller update is reported

#### Scenario: Same version
- **WHEN** the controller runs `1.10.0` and `1.10.0` is the latest release
- **THEN** no controller update is reported

#### Scenario: Controller on a fork build
- **WHEN** the controller runs `1.10.0-fork1` and `1.10.0-fork2` is the latest release
- **THEN** no controller update is reported

#### Scenario: Controller version not known yet
- **WHEN** the controller has not reported a version and `1.10.0-fork4` is the latest release
- **THEN** a controller update is reported until the controller reports its version, as before
