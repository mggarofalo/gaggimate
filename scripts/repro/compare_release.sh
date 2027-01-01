#!/usr/bin/env bash
# Compares a build's SHA256SUMS (from scripts/repro/release_build.sh or archive.sh rebuild) with the SHA-256
# digests GitHub holds for the files of a published release. Only reads; needs the gh CLI.
# Usage: scripts/repro/compare_release.sh TAG SHA256SUMS   (GM_RELEASE_REPO_SLUG, default mggarofalo/gaggimate)
set -euo pipefail
tag="$1" sums="$2" repo="${GM_RELEASE_REPO_SLUG:-mggarofalo/gaggimate}"

released="$(gh release view "$tag" --repo "$repo" --json assets \
    --jq '.assets[] | select(.name | test("\\.(bin|elf)$")) | "\(.digest | sub("^sha256:"; ""))  \(.name)"' | LC_ALL=C sort -k2)"
[ -n "$released" ] || { echo "release $tag of $repo has no .bin or .elf file" >&2; exit 1; }

# Every file the release carries must be in the build with the same digest. (Releases before ELF files were
# attached carry fewer files than a build makes; those extra files are not an error.)
missing=0
while read -r digest name; do
    built="$(awk -v n="$name" '$2 == n { print $1 }' "$sums")"
    if [[ "$name" == *-filesystem.bin ]]; then
        # Not the same bytes twice (the order the build machine lists data/p in); a build's sums cover its
        # contents instead. See scripts/repro/README.md.
        echo "skipped    $name (its bytes depend on the build machine)"
    elif [ "$built" = "$digest" ]; then
        echo "same       $name"
    else
        echo "DIFFERENT  $name (release $digest, build ${built:-none})"
        missing=1
    fi
done <<< "$released"
[ "$missing" -eq 0 ] || { echo "the build is not the release $tag" >&2; exit 1; }
echo "Every firmware, bootloader, partition and ELF file of release $tag is the same bytes as the build."
