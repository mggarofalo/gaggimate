#!/usr/bin/env python3
"""Regenerates the display's UI code from the EEZ Studio project, or checks that it is current.

    python3 scripts/eez/regenerate.py           # rewrite what the project changes
    python3 scripts/eez/regenerate.py --check   # change nothing; exit 1 if anything would change

The project is built in a scratch copy (build-project.mjs), so a failed build leaves the
tree alone. Studio's output is then compared with the committed files after both are
formatted the same way, because the committed files were run through clang-format and no
two clang-format versions agree on every line. A file that differs only in layout is not
touched, so the diff after a project edit holds that edit and nothing else.

Needs EEZ Studio (docs/eez-ui.md says which version), Node 22 and clang-format.
"""

import argparse
import json
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
PROJECT = REPO / "eez-ui" / "gaggimate.eez-project"
MANIFEST = ".eez-project-build"  # Studio's list of the files its last build wrote
FORMATTED = {".c", ".h", ".cpp"}
# What layout can differ in: a string or character literal on one line (kept as it is), a
# comment, or a run of white space.
LEXEME = re.compile(rb'''(?s)("(?:\\.|[^"\\\n])*"|'(?:\\.|[^'\\\n])*')|(/\*.*?\*/|//[^\n]*)|\s+''')


def destination() -> Path:
    """Where the project says its build goes, relative to the repository."""
    folder = json.loads(PROJECT.read_text(encoding="utf-8"))["settings"]["build"]["destinationFolder"]
    return (PROJECT.parent / folder).resolve().relative_to(REPO)


def manifest_files(folder: Path) -> list[str]:
    manifest = folder / MANIFEST
    return json.loads(manifest.read_text(encoding="utf-8"))["files"] if manifest.exists() else []


def build(scratch: Path, dest: Path) -> Path:
    """Builds a copy of the project in `scratch` and returns the folder Studio wrote."""
    shutil.copytree(PROJECT.parent, scratch / PROJECT.parent.relative_to(REPO))
    out = scratch / dest
    out.mkdir(parents=True)
    project = scratch / PROJECT.relative_to(REPO)
    done = subprocess.run(["node", str(Path(__file__).with_name("build-project.mjs")), str(project)], stdout=sys.stderr)
    if done.returncode != 0:
        sys.exit("eez: the build failed; nothing was changed")
    return out


def formatted(path: Path, name: str) -> bytes:
    """The file as the repository's clang-format style lays it out.

    The name given to clang-format ends in .cpp: the repository's .clang-format sets its
    column limit for C++ only, and the committed C files were formatted by a clang-format
    old enough to apply that to C as well.
    """
    content = path.read_bytes()
    if path.suffix not in FORMATTED:
        return content
    assumed = REPO / "src" / (name.replace("/", "_") + ".cpp")
    return subprocess.run(
        ["clang-format", f"--assume-filename={assumed}"], input=content, stdout=subprocess.PIPE, check=True
    ).stdout


def comparable(content: bytes, path: Path) -> bytes:
    """Formatted content without its layout: what must be equal for two files to be the same.

    Formatting alone does not make equal files equal: clang-format never rejoins a comment
    that an earlier run with a narrower column limit split, and some committed files have
    such comments. So outside literals a run of white space counts as one space, and a
    comment counts as its text without white space or the stars that lead its lines.
    """
    if path.suffix not in FORMATTED:
        return content

    def without_layout(found: re.Match) -> bytes:
        literal, comment = found.groups()
        if literal:
            return literal
        return re.sub(rb"[\s*]+", b"", comment) if comment else b" "

    return LEXEME.sub(without_layout, content)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--check", action="store_true", help="change nothing; exit 1 if the generated files are stale")
    args = parser.parse_args()

    for tool in ("node", "clang-format"):
        if not shutil.which(tool):
            sys.exit(f"eez: {tool} is not installed")

    dest = destination()
    committed = REPO / dest
    changes: list[tuple[str, str]] = []  # (what happens, file)

    with tempfile.TemporaryDirectory(prefix="eez-regenerate-") as scratch:
        built = build(Path(scratch), dest)
        new_files = manifest_files(built)
        if not new_files:
            sys.exit("eez: Studio wrote no manifest; nothing was changed")

        for name in new_files:
            old, new = committed / name, built / name
            if not new.exists():
                sys.exit(f"eez: Studio's manifest lists {name} but did not write it; nothing was changed")
            content = formatted(new, name)
            if old.exists() and comparable(formatted(old, name), old) == comparable(content, new):
                continue
            changes.append(("changed" if old.exists() else "added", name))
            if not args.check:
                old.parent.mkdir(parents=True, exist_ok=True)
                old.write_bytes(content)

        # As Studio does: a file its last build wrote and this one did not is removed.
        for name in sorted(set(manifest_files(committed)) - set(new_files)):
            changes.append(("removed", name))
            if not args.check:
                (committed / name).unlink(missing_ok=True)

        if (built / MANIFEST).read_bytes() != (committed / MANIFEST).read_bytes():
            changes.append(("changed", MANIFEST))
            if not args.check:
                shutil.copyfile(built / MANIFEST, committed / MANIFEST)

    for what, name in changes:
        print(f"{what}: {dest / name}")
    if not changes:
        print(f"eez: {dest} matches {PROJECT.relative_to(REPO)}")
        return 0
    if args.check:
        print(f"eez: {dest} is stale; run scripts/eez/regenerate.py", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
