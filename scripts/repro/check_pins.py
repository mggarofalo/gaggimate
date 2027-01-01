#!/usr/bin/env python3
"""Fails when a build input is not pinned to one exact version or commit.

Reads platformio.ini, lib/*/library.json, scripts/repro/requirements.txt and the workflows that build the fork.
A range, a branch, a tag or a missing version means a later build can silently use something else, which is how a
release stops being rebuildable (see "Rebuilding a release" in FORK.md). Also fails when two files pin one
library differently.

Usage: scripts/repro/check_pins.py [repository root]
Self-test: scripts/repro/check_pins.py --self-test
"""
import configparser
import json
import re
import sys
from pathlib import Path

# Libraries that are part of the framework package, which is itself pinned.
FRAMEWORK_LIBRARIES = {"FS", "SPIFFS", "LittleFS", "Wire", "SPI"}
EXACT_VERSION = re.compile(r"^\d+(\.\d+)*([+-][0-9A-Za-z.+-]+)?$")
GIT_COMMIT = re.compile(r"#[0-9a-f]{40}$")
# Workflows that run in the fork and install PlatformIO.
WORKFLOWS = ["build.yml", "fork-ci.yml", "fork-rebuild.yml", "check.yml", "ota-testbench.yml"]


def classify(spec):
    """Returns (name, pin) for a dependency spec, or raises ValueError saying why it is not exact."""
    spec = spec.strip()
    if spec.startswith(("http://", "https://", "git+")):
        if not GIT_COMMIT.search(spec):
            raise ValueError("a git URL must end in #<40-character commit>")
        url, commit = spec.rsplit("#", 1)
        return url.removesuffix(".git").lower(), commit
    if spec.startswith("file://"):
        return None
    name, at, version = spec.partition("@")
    name, version = name.strip(), version.strip()
    if not at:
        raise ValueError("no version")
    if not EXACT_VERSION.match(version):
        raise ValueError(f"'{version}' is not one exact version")
    return name.lower(), version


def ini_entries(root):
    parser = configparser.ConfigParser(interpolation=None, strict=False)
    parser.read(root / "platformio.ini", encoding="utf-8")
    for section in parser.sections():
        for key in ("lib_deps", "lib_deps_default", "platform_packages", "platform"):
            if not parser.has_option(section, key):
                continue
            for line in parser.get(section, key).splitlines():
                line = line.split(" ;")[0].strip()
                if not line or line.startswith((";", "#", "${")):
                    continue
                if key.startswith("lib_deps") and ("/" not in line and "@" not in line):
                    # A bare name is a library in lib/ or in the framework; neither comes from a registry.
                    continue
                yield f"platformio.ini [{section}] {key}", line


def manifest_entries(root):
    for manifest in sorted((root / "lib").glob("*/library.json")):
        where = str(manifest.relative_to(root))
        for name, version in json.loads(manifest.read_text(encoding="utf-8")).get("dependencies", {}).items():
            if name in FRAMEWORK_LIBRARIES or version.startswith("file://"):
                continue
            yield where, version if version.startswith(("http", "git+")) else f"{name}@{version}"


def requirement_problems(root):
    path = root / "scripts/repro/requirements.txt"
    for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        line = line.split("#")[0].strip()
        if line and not re.match(r"^[A-Za-z0-9_.-]+==[0-9][0-9A-Za-z.+!-]*$", line):
            yield f"{path.relative_to(root)}:{number}: '{line}' is not name==version"


def workflow_problems(root):
    for name in WORKFLOWS:
        path = root / ".github/workflows" / name
        for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
            if re.search(r"\bpip3? install\b", line) and "-r scripts/repro/requirements.txt" not in line:
                yield f".github/workflows/{name}:{number}: pip installs something other than scripts/repro/requirements.txt"


def problems(root):
    found = []
    pins = {}
    for where, spec in list(ini_entries(root)) + list(manifest_entries(root)):
        try:
            pin = classify(" ".join(spec.split()).replace(" @ ", "@"))
        except ValueError as error:
            found.append(f"{where}: {spec}: {error}")
            continue
        if pin is None:
            continue
        name, version = pin
        # The registry owner is optional in a spec, so compare by the last part of the name.
        key = name.rsplit("/", 1)[-1]
        first = pins.setdefault(key, (version, where))
        if first[0] != version:
            found.append(f"{where}: {spec}: pinned as {first[0]} in {first[1]}")
    found.extend(requirement_problems(root))
    found.extend(workflow_problems(root))
    return found


def self_test():
    exact = ["owner/Name@1.2.3", "Name @ 1.2.3", "a/b@3.20017.241212+sha.dcc1105b", "native@1.2.1",
             "https://github.com/a/b.git#" + "a" * 40]
    loose = ["owner/Name@^1.2.3", "owner/Name@~1.2", "owner/Name", "Name@*", "Name@>=1.0",
             "https://github.com/a/b.git", "https://github.com/a/b#v1.0.7", "https://github.com/a/b#abc1234"]
    for spec in exact:
        classify(spec.replace(" @ ", "@"))
    for spec in loose:
        try:
            classify(spec)
        except ValueError:
            continue
        raise SystemExit(f"self-test: '{spec}' was accepted")
    print(f"self-test: {len(exact)} exact specs accepted, {len(loose)} loose specs refused")


def main(argv):
    if argv[1:] == ["--self-test"]:
        self_test()
        return 0
    root = Path(argv[1]) if len(argv) > 1 else Path(__file__).resolve().parents[2]
    found = problems(root)
    for line in found:
        print(line, file=sys.stderr)
    if found:
        print(f"{len(found)} build input(s) not pinned to one exact version", file=sys.stderr)
        return 1
    print("every build input is pinned to one exact version")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
