## 1. Pin the inputs (the images do not change)

- [ ] 1.1 `platformio.ini` and `lib/*/library.json`: every library, platform and platform package at the exact version or commit the `v1.10.0-fork6` CI run resolved
- [ ] 1.2 `scripts/repro/requirements.txt`: every Python package of that run; `build.yml`, `fork-ci.yml`, `check.yml` and `ota-testbench.yml` install it; exact Python and Node in `build.yml` and `fork-ci.yml`; a named runner image for the release build
- [ ] 1.3 `scripts/repro/check_pins.py` with its self-test, run by `fork-ci.yml`

## 2. Build time and ELF files

- [ ] 2.1 `scripts/auto_firmware_version.py` takes the build time from `SOURCE_DATE_EPOCH` when it is set; `build.yml` sets it to the tagged commit's time
- [ ] 2.2 `build.yml` attaches the three ELF files to the release

## 3. The archive and the offline build

- [ ] 3.1 `scripts/repro/Dockerfile`, `release_build.sh`, `archive.sh`, `container.sh`, `archive_tree.py`
- [ ] 3.2 An archive of this branch under `~/.cache/gaggimate-build-archive/`; two builds from it with the network off, compared with each other and with the build the archive was made from
- [ ] 3.3 The pinned build compared with the `v1.10.0-fork6` release files

## 4. Checks and bookkeeping

- [ ] 4.1 `scripts/repro/README.md`; FORK.md lists the new paths and edited upstream files and gains "Rebuilding a release"
- [ ] 4.2 The checks in FORK.md under "CI"; `openspec validate reproducible-build --strict`
