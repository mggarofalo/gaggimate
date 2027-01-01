#!/usr/bin/env bash
# The two things done inside the build image (scripts/repro/Dockerfile), at the checkout of the commit being
# archived. scripts/repro/archive.sh starts the container, checks the source out and calls this.
#   container.sh collect PLATFORM_DIR          network on: build the release, then pack what the build downloaded
#   container.sh rebuild PLATFORM_DIR OUT_DIR  network off: unpack, then build the release
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/../.."
CORE="$HOME/.platformio" NPM="$HOME/.npm"

case "${1:-}" in
collect)
    dir="$2"
    scripts/repro/release_build.sh "$dir/reference"
    python3 scripts/repro/archive_tree.py pack "$dir" "$CORE" "$PWD" "$NPM" "$(git log -1 --format=%ct)"
    mkdir -p "$dir/pip" "$dir/node"
    cp -R /opt/downloads/wheels /opt/downloads/requirements.txt "$dir/pip/"
    cp /opt/downloads/node-*.tar.xz "$dir/node/"
    {
        echo "commit $(git rev-parse HEAD)"
        echo "machine $(uname -m)"
        python3 --version
        echo "node $(node --version), npm $(npm --version)"
        git --version
        gzip --version | head -1
        pio --version
    } > "$dir/versions.txt"
    ;;
rebuild)
    dir="$2" out="$3"
    python3 scripts/repro/archive_tree.py unpack "$dir" "$CORE" "$PWD" "$NPM"
    # npm must not even try the network: a missing package then fails at once and by name.
    npm_config_offline=true scripts/repro/release_build.sh "$out"
    ;;
*)
    sed -n '2,6p' "${BASH_SOURCE[0]}" >&2
    exit 2
    ;;
esac
