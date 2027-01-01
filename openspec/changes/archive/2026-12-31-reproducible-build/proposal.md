## Why

A fork release cannot be built again. The machine is expected to run another 5 to 10 years on a platform (Arduino core 2.0.17, ESP-IDF 4.4) whose libraries have stopped moving and are starting to disappear.

- `platformio.ini` and `lib/*/library.json` name `NimBLE-Arduino`, `Nanopb`, `ArduinoJson`, `MQTT`, `MAX31855`, `ADS1X15`, `AsyncDelay`, `Improv WiFi Library` and `Unity` by range, `esp-arduino-ble-scales` by a tag and `PSM` by whatever its default branch holds. The platform names its framework, esptool and mklittlefs packages by range. CI runs `pip install --upgrade platformio` and takes whatever Python packages are current, and whatever Node 22 and `ubuntu-latest` are that day.
- The PlatformIO registry stopped serving `lewisxhe/SensorLib @ 0.2.3` on or before 2026-12-30, which broke the build until the fork pinned it by commit.
- `scripts/auto_firmware_version.py` stamps the time of the build into every image, so no two builds of one commit are the same bytes, and a rebuild cannot be checked against a release.
- A release carries the `.bin` files but not the ELF files, which are what turns a crash's addresses or a core dump into function names and lines.

## What Changes

- Every library, platform, platform package and Python package is named by one exact version or commit, and CI fails when one is not. The versions are the ones the CI run that built `v1.10.0-fork6` resolved (run 53059234331, 2027-01-01), read from its log.
- The release workflow builds on a named runner image, with an exact Python and Node, and stamps the tagged commit's time into the firmware in place of the time of the build. A build with no `SOURCE_DATE_EPOCH` stamps the time of the build, as before.
- Each release also carries the ELF file of each of its three firmware images.
- New scripts write a build archive: the build image, and every PlatformIO package, library, Python wheel and npm package a release build downloads, in one directory tree with SHA-256 sums; and build a release from that tree with the network off, comparing the result with the build the archive was made from.

Runs off-device: build files, CI and scripts. No source file of either board changes, and `PROTOCOL_VERSION` does not change. The firmware images differ from an unpinned build of the same commit only in the build time string.

Out of scope:

- Uploading the archive anywhere. It is written on the machine that makes it; where it is kept is the owner's decision (see design).
- A CI job that rebuilds offline. It needs the archive to be somewhere CI can read.
- The app web bundle (`app-web.zip`), the simulator and the native test environment, beyond pinning their inputs.
- Moving to a newer platform, and any change to what the firmware does.

Upstream candidate: the `SOURCE_DATE_EPOCH` line and the ELF files, possibly. Not sent from here.

## Capabilities

### New Capabilities
- `reproducible-release`: what a fork release is built from, what it carries besides the images, and how it is built again without the network.

### Modified Capabilities

None.

## Impact

- New: `scripts/repro/` (`requirements.txt`, `check_pins.py`, `Dockerfile`, `release_build.sh`, `archive.sh`, `container.sh`, `archive_tree.py`, `README.md`).
- Edited upstream files: `platformio.ini`, `lib/GaggiMateController/library.json`, `lib/NanoPbComm/library.json`, `lib/overrides/library.json` (versions only), `scripts/auto_firmware_version.py`, `.github/workflows/build.yml`, `check.yml` and `ota-testbench.yml`. See design.
- Edited fork files: `.github/workflows/fork-ci.yml`, `FORK.md`.
