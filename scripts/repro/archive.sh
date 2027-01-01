#!/usr/bin/env bash
# Makes and uses the build archive: everything a release build downloads, with hashes, in one directory tree, and
# a build from that tree with the network off. scripts/repro/README.md says what the tree holds and why.
#
#   archive.sh create [REF]        build REF (default HEAD) in the build image with the network on, and write
#                                  $GM_BUILD_ARCHIVE/<version>/ from what the build downloaded
#   archive.sh verify DIR          check every file of the archive DIR against its SHA256SUMS
#   archive.sh rebuild DIR OUT     verify, then build DIR's source with the network off into OUT, and compare the
#                                  result with the build the archive was made from
#
# Needs git and Docker. GM_BUILD_ARCHIVE defaults to ~/.cache/gaggimate-build-archive. GM_BUILD_PLATFORM
# (linux/amd64 or linux/arm64) defaults to the Docker server's own, which needs no emulation.
set -Eeuo pipefail

ROOT="${GM_BUILD_ARCHIVE:-$HOME/.cache/gaggimate-build-archive}"
PLATFORM="${GM_BUILD_PLATFORM:-linux/$(docker version --format '{{.Server.Arch}}')}"
PLATFORM_DIR="${PLATFORM/\//-}"
WORK=/home/runner/work/gaggimate/gaggimate
# Checks the archived commit out at the CI runner's path, then runs scripts/repro/container.sh from it.
BOOT='set -euo pipefail
git init -q .
git fetch -q /archive/source/gaggimate.bundle "refs/tags/*:refs/tags/*"
git fetch -q /archive/source/gaggimate.bundle refs/repro/source
git checkout -q --detach FETCH_HEAD
exec scripts/repro/container.sh "$@"'

die() { echo "archive.sh: $*" >&2; exit 1; }
sums() { if command -v sha256sum >/dev/null; then sha256sum "$@"; else shasum -a 256 "$@"; fi; }
image_of() { cat "$1/$PLATFORM_DIR/image/name.txt"; }

create() {
    local ref="${1:-HEAD}" repo commit version dest context image
    repo="$(git rev-parse --show-toplevel)"
    commit="$(git -C "$repo" rev-parse --verify "$ref^{commit}")"
    version="$(git -C "$repo" describe --tags --match 'v*' "$commit")"
    dest="$ROOT/$version"
    [ ! -e "$dest/$PLATFORM_DIR" ] || die "$dest/$PLATFORM_DIR exists; an archive is written once"
    mkdir -p "$dest/source" "$dest/$PLATFORM_DIR/image"
    # Half an archive must not be mistaken for one.
    trap 'rm -rf "$dest/$PLATFORM_DIR" "$dest/SHA256SUMS"; echo "archive.sh: create failed; removed $dest/$PLATFORM_DIR" >&2' ERR

    # The source, with the v* tags `git describe` names the version from. A bundle needs a ref to carry a commit.
    if [ ! -e "$dest/source/gaggimate.bundle" ]; then
        git -C "$repo" update-ref refs/repro/source "$commit"
        # shellcheck disable=SC2046
        git -C "$repo" bundle create -q "$dest/source/gaggimate.bundle" refs/repro/source \
            $(git -C "$repo" tag --merged "$commit" --list 'v*' | sed 's,^,refs/tags/,')
        git -C "$repo" update-ref -d refs/repro/source
    fi

    # The image is built from the commit's own files, not from the working tree.
    context="$(mktemp -d)"
    git -C "$repo" archive "$commit" scripts/repro | tar -x -C "$context"
    image="gaggimate-build:$version-${PLATFORM#linux/}"
    docker build -q --platform "$PLATFORM" -t "$image" "$context/scripts/repro"
    echo "$image" > "$dest/$PLATFORM_DIR/image/name.txt"
    docker save "$image" | gzip > "$dest/$PLATFORM_DIR/image/gaggimate-build.tar.gz"

    docker run --rm --platform "$PLATFORM" -v "$dest:/archive" -w "$WORK" "$image" \
        bash -c "$BOOT" boot collect "/archive/$PLATFORM_DIR"

    cp "$context/scripts/repro/archive.sh" "$context/scripts/repro/README.md" "$dest/"
    rm -rf "$context"
    (cd "$dest" && find . -type f ! -name SHA256SUMS | LC_ALL=C sort | while read -r file; do sums "$file"; done > SHA256SUMS)
    trap - ERR
    echo "Archive of $version for $PLATFORM: $dest ($(du -sh "$dest" | cut -f1))"
}

verify() {
    local dir="$1"
    [ -f "$dir/SHA256SUMS" ] || die "$dir has no SHA256SUMS"
    (cd "$dir" && sums -c SHA256SUMS --quiet) || die "$dir does not match its SHA256SUMS; do not build from it"
    # A file the sums do not name is as wrong as one that changed.
    (cd "$dir" && find . -type f ! -name SHA256SUMS | LC_ALL=C sort | diff - <(sed 's/^[0-9a-f]*  //' SHA256SUMS | LC_ALL=C sort)) \
        || die "$dir holds files its SHA256SUMS does not name, or lacks some it names"
    echo "$dir matches its SHA256SUMS"
}

rebuild() {
    local dir out image
    dir="$(cd "$1" && pwd)"
    out="$(mkdir -p "$2" && cd "$2" && pwd)"
    [ -d "$dir/$PLATFORM_DIR" ] || die "$dir has no $PLATFORM_DIR; set GM_BUILD_PLATFORM to one of: $(cd "$dir" && echo linux-*)"
    verify "$dir"
    image="$(image_of "$dir")"
    gzip -dc "$dir/$PLATFORM_DIR/image/gaggimate-build.tar.gz" | docker load -q
    # --network none leaves the container a loopback interface and nothing else.
    docker run --rm --network none --platform "$PLATFORM" -v "$dir:/archive:ro" -v "$out:/out" -w "$WORK" "$image" \
        bash -c "$BOOT" boot rebuild "/archive/$PLATFORM_DIR" /out
    if diff "$dir/$PLATFORM_DIR/reference/SHA256SUMS" "$out/SHA256SUMS"; then
        echo "Every firmware, bootloader, partition and ELF file in $out is the same bytes as in the build the archive was made from, and the filesystem image holds the same files."
    else
        die "the files above differ from the build the archive was made from (left: archive, right: $out)"
    fi
}

case "${1:-}" in
create) create "${2:-}" ;;
verify) [ $# -eq 2 ] || die "usage: archive.sh verify DIR"; verify "$2" ;;
rebuild) [ $# -eq 3 ] || die "usage: archive.sh rebuild DIR OUT"; rebuild "$2" "$3" ;;
*) sed -n '2,13p' "${BASH_SOURCE[0]}" >&2; exit 2 ;;
esac
