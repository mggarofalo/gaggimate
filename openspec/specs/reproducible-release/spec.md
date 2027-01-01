# reproducible-release Specification

## Purpose

Defines what a fork release is built from and how it is built again: every input named by one exact version, the build time given rather than taken from the clock, the ELF files kept with the release, and a build archive from which the release can be rebuilt with the network off. FORK.md ("Rebuilding a release") and `scripts/repro/README.md` are the operating guides; this spec states the behaviour they rely on.

## Requirements

### Requirement: Every library, platform and package is named by one exact version
Every library, platform and platform package in `platformio.ini` and `lib/*/library.json` SHALL be named by one exact version, or for a git repository by a full commit id. The fork's CI SHALL fail when one is not, or when two files name different versions of one library (`scripts/repro/check_pins.py`). Libraries that are part of the framework package and libraries in `lib/` need no version.

#### Scenario: A range comes back with a rebase
- **WHEN** a rebase onto an upstream release brings `bblanchon/ArduinoJson@^7.2.1` back into `platformio.ini`
- **THEN** the fork's CI fails and names the line

#### Scenario: A branch or a tag is not a version
- **WHEN** a library is named by a git URL that ends in a tag, a branch, a short commit id or nothing
- **THEN** the check fails

#### Scenario: Two files disagree
- **WHEN** `platformio.ini` names `Nanopb@0.4.93` and a `library.json` names another version of it
- **THEN** the check fails and names both places

### Requirement: Every Python package of a build is named by one exact version
Every Python package a build installs SHALL be listed with one exact version in `scripts/repro/requirements.txt`. The workflows that build the fork SHALL install that list and nothing else, and the fork's CI SHALL fail when one of them installs anything else.

#### Scenario: A workflow upgrades PlatformIO
- **WHEN** a workflow that builds the fork runs `pip install --upgrade platformio`
- **THEN** the check fails and names the workflow and the line

### Requirement: The build time in the firmware can be given
The build time compiled into the firmware (`BUILD_TIMESTAMP`) SHALL be the time given by `SOURCE_DATE_EPOCH` when that variable is set, and the time of the build when it is not. A release built by `.github/workflows/build.yml` SHALL carry the commit time of the tagged commit.

#### Scenario: Same commit, built twice
- **WHEN** one commit is built twice with the same `SOURCE_DATE_EPOCH`, from the same inputs at the same paths
- **THEN** the two builds' firmware images, ELF files, bootloaders and partition tables are the same bytes, and their filesystem images hold the same files with the same contents and times

#### Scenario: A build on a desk
- **WHEN** `pio run` is started with no `SOURCE_DATE_EPOCH`
- **THEN** the firmware carries the time of that build, as before this change

### Requirement: A release carries the ELF file of each firmware image
A release SHALL carry, beside each `*-firmware.bin`, the ELF file it was made from, under the same name with the extension `.elf`. The ELF files SHALL hold nothing that the public source and the release's images do not already give: no credential and no signing key.

#### Scenario: Decoding a crash
- **WHEN** the display running a release prints a backtrace of addresses
- **THEN** `display-firmware.elf` from that release turns each address into a function, file and line

### Requirement: The build archive holds everything a release build downloads
`scripts/repro/archive.sh create` SHALL write a directory tree that holds the source of one commit, the image of the machine that builds it, and every PlatformIO platform, package and library, Python package and npm package the release build downloaded, with a SHA-256 sum for every file. `archive.sh verify` and `rebuild` SHALL refuse a tree that does not match its sums.

#### Scenario: A damaged archive
- **WHEN** one file of the archive has changed, is missing, or was added since the sums were written
- **THEN** `rebuild` stops before it builds anything and says the archive does not match its sums

### Requirement: A release can be built again with the network off
`scripts/repro/archive.sh rebuild` SHALL build the release from an archive in a container with no network, at the paths the CI runner builds at, and SHALL say whether every file it built is the same bytes as in the build the archive was made from. For the filesystem image, whose bytes depend on the order the build machine lists the seed profiles in, it SHALL compare the files the image holds.

#### Scenario: Offline rebuild
- **WHEN** an archive is rebuilt in a container whose only network interface is loopback
- **THEN** the build succeeds, every firmware image, ELF file, bootloader and partition table is the same bytes as in the build the archive was made from, and the filesystem image holds the same files
