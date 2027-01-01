## Context

`v1.10.0-fork6` was built by CI run 53059234331 on 2027-01-01 from commit 111272ab. Its log names every version it resolved, and its release files are the reference this change is checked against.

What the log and a rebuild showed:

- PlatformIO Core 6.2.0 on Python 3.11.18, Node 22.24.0, runner image `ubuntu-26.04`. The ranges resolved to NimBLE-Arduino 1.4.3, Nanopb 0.4.93, ArduinoJson 7.4.3, MQTT 2.6.0, MAX31855 0.6.2, ADS1X15 0.5.4, AsyncDelay 1.1.2, Improv WiFi Library 0.0.4, Unity 2.6.1, PSM at `ae3718cb`, esp-arduino-ble-scales `v1.0.7` at `4e214ca7`; the platform's ranges to framework-arduinoespressif32 3.20017.241212+sha.dcc1105b, tool-esptoolpy 2.40900.250804 and tool-mklittlefs 1.203.210628.
- The build itself installs Python packages the first time it runs: esptool's (the platform's build script) and the nanopb generator's (`protobuf`, `grpcio-tools`). They write `firmware.bin` and the protocol code, so they are inputs too.
- The images hold absolute paths (`/home/runner/work/gaggimate/gaggimate`, `/home/runner/.platformio`) and a SHA-256 of their ELF file, which holds more paths. Only a build at the same paths can give the same bytes.
- The compiler packages are per host, and their prebuilt target libraries differ between hosts: `libgcc.a`, `libc.a` and `libstdc++.a` in `toolchain-xtensa-esp32s3 8.4.0+2021r2-patch5` have different SHA-256 sums in the linux x86-64 and linux arm64 packages. A build on an arm64 host links different library code, and gave a headless image 144 bytes longer than the release's. Only an x86-64 build can equal a release.
- The time the version script stamps, `BUILD_TIMESTAMP`, is in no image: nothing uses the macro. Three other times are in a release. HomeSpan compiles `__DATE__` and `__TIME__` into the display images (GCC takes both from `SOURCE_DATE_EPOCH` when it is set). gzip writes the time of each of the 99 compressed web assets into its header. mklittlefs writes the time of each seed profile into the filesystem image. The controller image holds no time: the pinned build of it is the fork6 file, byte for byte.
- The filesystem image also depends on the order in which the build machine's filesystem lists `data/p`. The CI log and two local builds list the same seven files in three different orders.

## Decisions

**The versions are CI's, read from the fork6 log, not from a local build.** A local build on the Mac resolves the same library versions today but a different host's compiler package. Nothing is chosen by hand.

**Exact versions in the files that already name the libraries.** PlatformIO has no lock file. The ranges are in `platformio.ini` and three `lib/*/library.json` files, so that is where the exact versions go, and `scripts/repro/check_pins.py` holds them to it and to each other in CI. The alternative, a list apart from those files, would be a second authority that the build does not read. The platform's own package ranges are overridden with `platform_packages`, set once in a `[pins]` section that the two device environments refer to; it cannot go in `[env]`, because the native environments would then install the device compilers.

**Two ranges stay, inside PlatformIO Core.** Core 6.2.0 asks for `tool-scons ~4.41101.0` and, for every project with a `test/` directory, `Unity ^2.6.1`. Neither can be overridden from the project. Core is pinned, the archive holds the versions it resolved (4.41101.0 and 2.6.1), and neither is linked into an image.

**Python packages: one requirements file for CI and the build image.** `scripts/repro/requirements.txt` lists all 34 packages of the fork6 run with `==`. Installing them before the build means the two build scripts find their packages present and install nothing. No `--hash` lines: the wheels differ by platform, and the archive's sums cover the files actually used.

**The build time is the tagged commit's.** `auto_firmware_version.py` reads `SOURCE_DATE_EPOCH`; `build.yml` sets it from `git log -1 --format=%ct`. The alternative, recording each build's own time with the release, needs a file per release that a rebuild must be given; the commit time needs nothing but the source. The cost is that the "build time" a device reports is when the commit was made, some minutes earlier than when CI built it. The same variable fixes GCC's `__DATE__` and `__TIME__`, and `scripts/repro/set_times.py` gives the web assets and the seed profiles that time before gzip and mklittlefs read it. Without the variable all of them are as before.

**The filesystem image's dependence on directory order is left, and its contents are compared instead.** Fixing it means replacing or wrapping mklittlefs, which has no option for the order. The image is flashed only at a first install over USB, never by an update, and holds the same seven files either way. Two offline builds in two containers on one machine gave two different images. So a build's `SHA256SUMS` leaves the image out and covers a listing of its unpacked contents (digest, time and path of each file), and `compare_release.sh` skips the image.

**ELF files as they are, uncompressed.** About 64 MB for a display image. They hold what the public source and the image already give (symbols, line tables, the runner's paths). The fork's release build has no secret in its environment: the signing key and update server steps run only in upstream's repository.

**The archive is the build image plus what the build downloaded, per host platform.**

- The image (`scripts/repro/Dockerfile`, saved with `docker save`) is the operating system, Python, Node, git, gzip and the Python packages: the things that must still run the 2021 compiler binaries in ten years. Its base is named by digest.
- Beside it, one tarball for each PlatformIO platform, package and library as PlatformIO installed it (with its `.piopm` record, so PlatformIO accepts it back without asking the registry), npm's cache directory, the wheels, the Node tarball, and a git bundle of the source with its version tags. `SHA256SUMS` covers every file.
- The tarballs are the installed trees, not the registry's own download files. PlatformIO deletes a download once it is unpacked and has no command that fetches without installing, so keeping the originals would mean a second client for the registry's API. The manifest records each package's registry owner, name and version, or its git URL and commit.
- `archive.sh create` makes the archive by running the release build once in the image with the network on, and keeps that build's files as the reference. `archive.sh rebuild` checks the sums, loads the image, and runs the same build in a container started with `--network none`, at the runner's paths, then compares.
- The archive is per host platform (`linux-amd64`, `linux-arm64`), because the compiler packages are. `linux-amd64` is the one that can equal a release.

Two independent reviewers were asked for a design without being shown this one, and a third reconciled them and checked their outside claims. All three recommended original downloads with sums as the authority, a linux x86-64 image derived from them, a run with `--network none` at the runner's paths, and a comparison with the release's sums. This design follows that, except for the registry originals (above).

**Where the archive is kept is not decided here.** This change writes it under `~/.cache/gaggimate-build-archive/` and uploads nothing, on the orchestrator's instruction. `~/.cache` is not durable. `scripts/repro/README.md` gives the recommendation: the archive as assets of the fork's GitHub release (each file is under the 2 GiB limit) made by the tag's CI run, and a second copy on the owner's own backup; rebuild from one copy once a year and after a Docker or macOS major upgrade.

**A CI job for the proof, not on every push.** `fork-rebuild.yml` makes the archive and rebuilds twice with the network off on a release tag, by hand, and on a pull request that changes `scripts/repro/`. It is the only place the x86-64 path runs natively: on the owner's Mac an x86-64 container runs under QEMU, which crashed the compiler at random: a build there finished only after 13 restarts. (What it built was right: its controller files are the fork6 release's.)

## Upstream files edited

- `platformio.ini`, `lib/GaggiMateController/library.json`, `lib/NanoPbComm/library.json`, `lib/overrides/library.json`: the versions are in these files.
- `scripts/auto_firmware_version.py`: the time is stamped there.
- `scripts/build_webui.sh`: one call, between the web build and gzip, which is the only point where the files exist and have not yet been compressed.
- `.github/workflows/build.yml`: the release is built there. `check.yml`, `ota-testbench.yml`: one line each, the PlatformIO install.

## Risks

- The archive is only as good as its last rebuild. A saved image that Docker no longer loads, or an x86-64 host that is no longer to hand, leaves sums that verify and a build that does not run. Mitigation: the yearly rebuild; the image is also an ordinary OCI tarball whose layers are plain tar files.
- The pins name versions a registry can withdraw, as it did SensorLib's. CI then fails on a clean runner. Mitigation: the archive holds them; the fix is the one used for SensorLib, a git commit.
- `ubuntu-26.04`, Python 3.11.18 and Node 22.24.0 will leave the hosted runners one day. The release build then fails loudly, and the versions must be moved on purpose, with a comparison against the last release.
