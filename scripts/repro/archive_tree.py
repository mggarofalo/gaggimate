#!/usr/bin/env python3
"""Packs what a build downloaded into the archive tree, and puts it back.

After a release build with the network on, `pack` writes one tarball for each PlatformIO platform, package and
library the build installed, and one for npm's cache, with a manifest saying where each goes back. `unpack`
restores them, so the same build runs with the network off. Hashes are not kept here: the archive's SHA256SUMS
covers every file, and scripts/repro/offline_build.sh checks it before anything is unpacked.

Runs inside the build image (scripts/repro/Dockerfile); needs the `zstd` command.

    archive_tree.py pack   ARCHIVE CORE_DIR PROJECT_DIR NPM_CACHE EPOCH
    archive_tree.py unpack ARCHIVE CORE_DIR PROJECT_DIR NPM_CACHE
"""
import hashlib
import json
import re
import subprocess
import sys
import tarfile
from pathlib import Path

MANIFEST = "platformio/manifest.json"
# The three environments a release builds (.github/workflows/build.yml).
ENVIRONMENTS = ["controller", "display", "display-headless"]


def git_output(directory, *arguments):
    return subprocess.run(["git", "-C", str(directory), *arguments], check=True, capture_output=True,
                          text=True).stdout.strip()


def package_identity(directory):
    """Name, version and origin of an installed PlatformIO package.

    A registry package has the .piopm file PlatformIO wrote. A library from a git URL is the clone itself, with
    its .git directory, which is how PlatformIO knows it again; its version here is the commit.
    """
    meta_file = directory / ".piopm"
    if meta_file.exists():
        meta = json.loads(meta_file.read_text(encoding="utf-8"))
        spec = meta.get("spec") or {}
        origin = spec.get("uri") or f"registry:{spec.get('owner')}/{spec.get('name')}"
        return meta["name"], meta["version"], origin
    if (directory / ".git").is_dir():
        return directory.name, git_output(directory, "rev-parse", "HEAD"), git_output(directory, "remote", "get-url", "origin")
    raise SystemExit(f"{directory}: neither a .piopm file nor a git clone, so PlatformIO did not install it")


def normalised(epoch):
    def apply(info):
        info.mtime = epoch
        info.uid = info.gid = 0
        info.uname = info.gname = ""
        return info
    return apply


def members(directory):
    """Every path below directory, sorted, without what running a tool leaves behind: Python's bytecode caches
    and npm's logs."""
    for path in sorted(directory.rglob("*")):
        if not {"__pycache__", "_logs"}.intersection(path.relative_to(directory).parts):
            yield path


def write_tarball(directory, destination, epoch):
    """Writes directory as destination (.tar.zst); returns the SHA-256 of the tar stream before compression.

    Names are sorted and times, owners and groups fixed, so the same tree always gives the same tar stream.
    """
    destination.parent.mkdir(parents=True, exist_ok=True)
    digest = hashlib.sha256()
    with open(destination, "wb") as out:
        zstd = subprocess.Popen(["zstd", "-q", "-10", "-T0", "-c"], stdin=subprocess.PIPE, stdout=out)

        class Tee:
            def write(self, data):
                digest.update(data)
                zstd.stdin.write(data)
                return len(data)

        with tarfile.open(fileobj=Tee(), mode="w|", format=tarfile.PAX_FORMAT) as tar:
            for path in members(directory):
                tar.add(path, arcname=str(path.relative_to(directory)), recursive=False, filter=normalised(epoch))
        zstd.stdin.close()
        if zstd.wait() != 0:
            raise SystemExit(f"zstd failed writing {destination}")
    return digest.hexdigest()


def safe(name):
    return re.sub(r"[^A-Za-z0-9._+-]", "_", name)


def pack(archive, core_dir, project_dir, npm_cache, epoch):
    entries = []

    def add(kind, directory, restore_to):
        name, version, origin = package_identity(directory)
        file = f"platformio/{kind}/{safe(name)}@{safe(version)}.tar.zst"
        stream_hash = write_tarball(directory, archive / file, epoch)
        entries.append({"kind": kind, "name": name, "version": version, "origin": origin, "file": file,
                        "tar_sha256": stream_hash, "restore_to": [restore_to]})

    for directory in sorted((core_dir / "platforms").iterdir()):
        add("platforms", directory, f"core:platforms/{directory.name}")
    for directory in sorted((core_dir / "packages").iterdir()):
        add("packages", directory, f"core:packages/{directory.name}")

    libraries = {}
    for env in ENVIRONMENTS:
        for directory in sorted((project_dir / ".pio/libdeps" / env).iterdir()):
            if not directory.is_dir():
                continue
            name, version, origin = package_identity(directory)
            if origin.startswith("file://"):
                continue  # a copy of a library in lib/; it is in the source, and PlatformIO copies it again
            restore_to = f"project:.pio/libdeps/{env}/{directory.name}"
            known = libraries.get(name)
            if known is None:
                add("libraries", directory, restore_to)
                libraries[name] = entries[-1]
                continue
            # The same library in another environment must be the same bytes; one tarball then serves both.
            scratch = archive / "platformio/libraries/.compare.tar.zst"
            stream_hash = write_tarball(directory, scratch, epoch)
            scratch.unlink()
            # A git clone's .git directory is not the same bytes twice; the commit is what must agree.
            same = known["version"] == version and ((directory / ".git").is_dir() or known["tar_sha256"] == stream_hash)
            if not same:
                raise SystemExit(f"{name}: environment {env} holds different contents from an earlier one")
            known["restore_to"].append(restore_to)

    # All of npm's directory, not only _cacache: install scripts keep the binaries they download beside it
    # (_prebuilds, _libvips) and look there before the network.
    npm_file = "npm/npm-cache.tar.zst"
    write_tarball(npm_cache, archive / npm_file, epoch)
    manifest = {"environments": ENVIRONMENTS, "packages": entries,
                "npm_cache": {"file": npm_file, "restore_to": "npm:"}}
    (archive / MANIFEST).write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    print(f"packed {len(entries)} PlatformIO packages and the npm cache into {archive}")


def extract(tarball, destination):
    destination.mkdir(parents=True, exist_ok=False)
    zstd = subprocess.Popen(["zstd", "-q", "-d", "-c", str(tarball)], stdout=subprocess.PIPE)
    with tarfile.open(fileobj=zstd.stdout, mode="r|") as tar:
        tar.extractall(destination, filter="tar")
    if zstd.wait() != 0:
        raise SystemExit(f"zstd failed reading {tarball}")


def unpack(archive, core_dir, project_dir, npm_cache):
    roots = {"core": core_dir, "project": project_dir, "npm": npm_cache}

    def target(restore_to):
        root, _, relative = restore_to.partition(":")
        return roots[root] / relative if relative else roots[root]

    manifest = json.loads((archive / MANIFEST).read_text(encoding="utf-8"))
    for entry in manifest["packages"]:
        for restore_to in entry["restore_to"]:
            extract(archive / entry["file"], target(restore_to))
    extract(archive / manifest["npm_cache"]["file"], target(manifest["npm_cache"]["restore_to"]))
    print(f"unpacked {len(manifest['packages'])} PlatformIO packages and the npm cache from {archive}")


def main(argv):
    if len(argv) == 7 and argv[1] == "pack":
        pack(*(Path(p) for p in argv[2:6]), int(argv[6]))
    elif len(argv) == 6 and argv[1] == "unpack":
        unpack(*(Path(p) for p in argv[2:6]))
    else:
        raise SystemExit(__doc__)


if __name__ == "__main__":
    main(sys.argv)
