# Building a release again

A fork release can be built again, with the network off, from the build archive. FORK.md ("Rebuilding a release")
is the short version; this is the reference.

## What is pinned, and where

| Input | Where the exact version is |
| --- | --- |
| Libraries, PlatformIO platforms and platform packages | `platformio.ini`, `lib/*/library.json` |
| PlatformIO Core and every other Python package | `scripts/repro/requirements.txt` |
| npm packages | `web/package-lock.json` (upstream's) |
| Python, Node, the runner image | `.github/workflows/build.yml` |
| The build image's base and Node | `scripts/repro/Dockerfile` |

`scripts/repro/check_pins.py` fails CI when a library, platform, package or Python package is named by a range,
a tag or a branch. The versions are the ones the CI run that built `v1.10.0-fork6` used.

To change a version: change it in every file that names it, tag a release, and make a new archive.

## The archive

```shell
scripts/repro/archive.sh create v1.10.0-fork7     # network on; writes ~/.cache/gaggimate-build-archive/v1.10.0-fork7/
scripts/repro/archive.sh verify  ~/.cache/gaggimate-build-archive/v1.10.0-fork7
scripts/repro/archive.sh rebuild ~/.cache/gaggimate-build-archive/v1.10.0-fork7 /tmp/rebuilt   # network off
scripts/repro/compare_release.sh v1.10.0-fork7 /tmp/rebuilt/SHA256SUMS                          # against GitHub
```

It needs git and Docker, nothing else. `GM_BUILD_ARCHIVE` moves the archive root; `GM_BUILD_PLATFORM` picks
`linux/amd64` or `linux/arm64` (default: the Docker server's own).

```
<version>/
  SHA256SUMS               every file below
  README.md, archive.sh    this file and the script, as they were at that commit
  source/gaggimate.bundle  the commit and the v* tags that name its version (git bundle)
  linux-amd64/
    image/                 the build image (docker save, gzip) and its name
    pip/                   the wheels and requirements.txt the image was built from
    node/                  the Node tarball the image was built from
    platformio/            one tarball per platform, package and library, and manifest.json
    npm/                   npm's cache directory after `npm ci`
    reference/             the release files of the build the archive was made from, and their SHA256SUMS
    versions.txt           the tools in the image
```

`create` builds the release once in the image with the network on, then packs what that build downloaded.
`rebuild` checks the sums, loads the image, and runs the same build in a container started with
`--network none` (loopback only), then compares its files with `reference/`.

The image is the machine: operating system, Python, Node, git, gzip and the Python packages. The rest of the tree
is what PlatformIO and npm would have fetched. The source is checked out at
`/home/runner/work/gaggimate/gaggimate` and PlatformIO's directory is `/home/runner/.platformio`, the CI runner's
paths, because the images contain absolute paths and a hash of an ELF file that contains more of them.

## What makes two builds the same bytes, and what does not

Same bytes needs the same commit, the same inputs (the archive), the same paths (the image), the same host
architecture, and the same `SOURCE_DATE_EPOCH`. `build.yml` and `release_build.sh` set that to the commit's time.
It decides the compiler's `__DATE__` and `__TIME__` (HomeSpan compiles its own build time into the display
images), the time in each web asset's gzip header, the time of each seed profile in the filesystem image, and
`BUILD_TIMESTAMP` in `src/version.h` (which no code uses today, so it is in no image). The controller image holds
no time at all.

What still differs:

- **Host architecture.** The compiler packages for linux x86-64 and linux arm64 carry different builds of
  `libgcc.a`, `libc.a` and `libstdc++.a`, so an arm64 build is not the release, though it is the same source.
  Releases are built on x86-64; only a `linux-amd64` archive can equal one.
- **`display-filesystem.bin`** (and its copy `display-headless-filesystem.bin`). mklittlefs writes the seed
  profiles in the order the build machine's filesystem lists them, and that order changed between two builds
  in two containers on one machine. The image holds the same seven files with the same times either way, and is
  flashed only at a first install over USB, never by an update. So a build's `SHA256SUMS` covers
  `display-filesystem.contents.txt`, a listing of the unpacked image (digest, time, path), in place of the
  image, and `compare_release.sh` skips it. Making the image itself repeatable means replacing or wrapping
  mklittlefs, which has no option for the order.
- **`app-web.zip`**, the native app's web bundle, is not rebuilt here.
- **PlatformIO Core's own two ranges**, `tool-scons ~4.41101.0` and `Unity ^2.6.1`, cannot be pinned from the
  project. The archive holds what they resolved to; neither is linked into an image.

## Where to keep an archive

`~/.cache` is not a place to keep anything. An archive is a few GB of redistributable open-source files.

1. Attach it to the fork's GitHub release for the tag. Every file is under GitHub's 2 GiB limit per release
   file. Best made by the tag's own CI run, on x86-64, so the archive and the release come from one build.
2. Keep a second copy on a backup of your own (Dropbox or a disk), which does not depend on GitHub.
3. Once a year, and after a major Docker or macOS upgrade, run `archive.sh rebuild` from one copy. An archive
   whose sums verify but which has not been run is an assumption.

On an Apple Silicon Mac, a `linux-amd64` archive builds under emulation. Colima's QEMU emulation crashed the
2021 compiler at random (2026-12-31: one build needed 13 restarts, and then gave the right bytes); run x86-64
rebuilds on an x86-64 machine, or in CI
(`.github/workflows/fork-rebuild.yml`, which runs on a tag, by hand, and when these scripts change).

## Decoding a crash

Each release carries `board-firmware.elf`, `display-firmware.elf` and `display-headless-firmware.elf`.

```shell
gh release download v1.10.0-fork7 --repo mggarofalo/gaggimate --pattern 'display-firmware.elf'
~/.platformio/packages/toolchain-xtensa-esp32s3/bin/xtensa-esp32s3-elf-addr2line -pfiaC -e display-firmware.elf 0x4200abcd 0x4200ef01
```
