#!/usr/bin/env bash
# Builds the firmware files of a release into OUT_DIR, with their SHA-256 sums, in the order
# .github/workflows/build.yml builds them. That workflow is what publishes a release; this is the same build for
# the archive and the offline rebuild (scripts/repro/README.md), which compare their sums with the release's.
# Usage: scripts/repro/release_build.sh OUT_DIR
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/../.."
OUT="$(mkdir -p "$1" && cd "$1" && pwd)"

# The build time in the firmware is the commit's, as in build.yml.
export SOURCE_DATE_EPOCH="${SOURCE_DATE_EPOCH:-$(git log -1 --format=%ct)}"

git describe --tags --dirty --match "v*" > "$OUT/version.txt"
# Release names: the controller's files are board-*, as the display's updater expects. Each environment's files
# are copied as soon as it is built, as in build.yml: PlatformIO may empty .pio/build when the next one starts.
keep() {
    local env="$1" name="$2" file
    for file in firmware.bin firmware.elf partitions.bin bootloader.bin; do
        cp ".pio/build/$env/$file" "$OUT/$name-$file"
    done
}

scripts/build_webui.sh
pio run -e controller
keep controller board
pio run -t buildfs -e display
cp .pio/build/display/littlefs.bin "$OUT/display-filesystem.bin"
cp .pio/build/display/littlefs.bin "$OUT/display-headless-filesystem.bin"
pio run -e display
keep display display
pio run -e display-headless
keep display-headless display-headless

if [ -n "$(git status --porcelain)" ]; then
    echo "the build changed tracked files or left untracked ones:" >&2
    git status --short >&2
    exit 1
fi
(cd "$OUT" && sha256sum -- *.bin *.elf > SHA256SUMS)
echo "Built $(cat "$OUT/version.txt") (build time $(date -u -d "@$SOURCE_DATE_EPOCH" +%Y-%m-%dT%H:%M:%SZ)) into $OUT"
