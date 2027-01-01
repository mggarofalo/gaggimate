## 1. Pin the inputs (the images do not change)

- [x] 1.1 `platformio.ini` and `lib/*/library.json`: every library, platform and platform package at the exact version or commit the `v1.10.0-fork6` CI run resolved
- [x] 1.2 `scripts/repro/requirements.txt`: every Python package of that run; `build.yml`, `fork-ci.yml`, `check.yml` and `ota-testbench.yml` install it; exact Python and Node in `build.yml` and `fork-ci.yml`; a named runner image for the release build
- [x] 1.3 `scripts/repro/check_pins.py` with its self-test, run by `fork-ci.yml`

## 2. Build time and ELF files

- [x] 2.1 `scripts/auto_firmware_version.py` takes the build time from `SOURCE_DATE_EPOCH` when it is set; `build.yml` sets it to the tagged commit's time
- [x] 2.2 `build.yml` attaches the three ELF files to the release

## 3. The archive and the offline build

- [x] 3.1 `scripts/repro/Dockerfile`, `release_build.sh`, `archive.sh`, `container.sh`, `archive_tree.py`
- [x] 3.2 An archive of this branch under `~/.cache/gaggimate-build-archive/`; two builds from it with the network off, compared with each other and with the build the archive was made from
- [x] 3.3 The pinned build compared with the `v1.10.0-fork6` release files

## 4. Checks and bookkeeping

- [x] 4.1 `scripts/repro/README.md`; FORK.md lists the new paths and edited upstream files and gains "Rebuilding a release"
- [x] 4.2 The checks in FORK.md under "CI"; `openspec validate reproducible-build --strict`
