#!/usr/bin/env python3
"""The fork's additions to upstream's UI design project, as a script.

    python3 scripts/eez/fork_edits.py           # add what is missing to eez-ui/gaggimate.eez-project
    python3 scripts/eez/fork_edits.py --check   # change nothing; exit 1 if anything is missing or differs
    python3 scripts/eez/fork_edits.py --check --upstream master
                                                # also exit 1 unless the project is that commit's plus these edits

The project is upstream's file, so every fork edit to it can conflict at a rebase. Each edit
here only adds: a user widget, a widget at the end of a screen, a field at the end of a
structure. When the project conflicts in a rebase, take the side being rebased onto for
the whole file (in a rebase that side is "ours": upstream's project with the fork's earlier
edits), run this, and then regenerate (docs/eez-ui.md):

    git checkout --ours eez-ui/gaggimate.eez-project
    python3 scripts/eez/fork_edits.py && python3 scripts/eez/regenerate.py

An object's id is made from its place in the fork's additions (a version 5 UUID), not drawn
at random, so running this on upstream's file gives the committed file again, byte for
byte, and running it twice changes nothing. To change a fork widget, change it here and run
this: the script replaces its own objects by id.

Standard library only.
"""

import argparse
import json
import subprocess
import sys
import uuid
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
PROJECT = REPO / "eez-ui" / "gaggimate.eez-project"
NAMESPACE = uuid.UUID("6f1d8a52-3c0b-4e57-9a64-2d7b1c5e8f03")  # this fork's objects; any fixed value

# LVGL's flags for a new object, as Studio writes them (CLICKABLE is a field of its own).
DEFAULT_FLAGS = (
    "CLICK_FOCUSABLE|GESTURE_BUBBLE|PRESS_LOCK|SCROLLABLE|SCROLL_CHAIN_HOR|SCROLL_CHAIN_VER|SCROLL_ELASTIC"
    "|SCROLL_MOMENTUM|SCROLL_WITH_ARROW|SNAPPABLE"
)
NOT_SCROLLABLE = DEFAULT_FLAGS.replace("|SCROLLABLE", "")


def oid(*path: str) -> str:
    """The id of the fork object at `path`."""
    return str(uuid.uuid5(NAMESPACE, "/".join(path)))


def widget(kind: str, path: tuple, box: tuple, styles: dict, *, flags=DEFAULT_FLAGS, identifier=None, hidden=None,
           clickable=None, children=(), width_unit="px", height_unit="px", **own) -> dict:
    """A widget with its keys in the order Studio writes them. `hidden` is an expression."""
    left, top, width, height = box
    out = {
        "objID": oid(*path),
        "type": kind,
        "left": left,
        "top": top,
        "width": width,
        "height": height,
        "customInputs": [],
        "customOutputs": [],
        "style": {"objID": oid(*path, "style"), "useStyle": "default", "conditionalStyles": [], "childStyles": []},
        "timeline": [],
        "eventHandlers": [],
    }
    if identifier:
        out["identifier"] = identifier
    out |= {
        "leftUnit": "px",
        "topUnit": "px",
        "widthUnit": width_unit,
        "heightUnit": height_unit,
        "children": list(children),
        "widgetFlags": flags,
    }
    if hidden:
        out["hiddenFlag"] = hidden
    out["hiddenFlagType"] = "expression" if hidden else "literal"
    if clickable is not None:
        out["clickableFlag"] = clickable
    out |= {
        "clickableFlagType": "literal",
        "flagScrollbarMode": "",
        "flagScrollDirection": "",
        "scrollSnapX": "",
        "scrollSnapY": "",
        "checkedStateType": "literal",
        "disabledStateType": "literal",
        "states": "",
        "localStyles": {"objID": oid(*path, "localStyles"), "definition": {"MAIN": {"DEFAULT": styles}}},
        "group": "",
        "groupIndex": 0,
    }
    return out | own


def label(path: tuple, text: str, font: str, top: int, width: int, **more) -> dict:
    """One centred line of text, `top` px below the middle of its parent."""
    styles = {"align": "CENTER", "text_color": "NiceWhite", "text_font": font, "text_align": "CENTER"}
    return widget("LVGLLabelWidget", path, (0, top, width, 0), styles, height_unit="content", text=text,
                  textType="literal", longMode="WRAP", recolor=False, useStaticText=True, **more)


def user_widget(name: str, width: int, height: int, root: dict) -> dict:
    return {
        "objID": oid(name),
        "components": [root],
        "connectionLines": [],
        "localVariables": [],
        "componentGroups": [],
        "userProperties": [],
        "name": name,
        "left": 0,
        "top": 0,
        "width": width,
        "height": height,
        "isUsedAsUserWidget": True,
        "createAtStart": True,
        "deleteOnScreenUnload": False,
    }


def placed(name: str, path: tuple, box: tuple, **more) -> dict:
    """The user widget `name`, placed with the middle of `box` relative to the middle of its parent."""
    return widget("LVGLUserWidgetWidget", path, box, {"align": "CENTER"}, userWidgetPageName=name,
                  userPropertyValues={"objID": oid(*path, "userPropertyValues"), "values": {}}, **more)


def put(items: list, item: dict) -> None:
    """Replaces the object with `item`'s id, or adds `item` at the end."""
    for index, existing in enumerate(items):
        if existing["objID"] == item["objID"]:
            items[index] = item
            return
    items.append(item)


def named(items: list, name: str) -> dict:
    found = [item for item in items if item["name"] == name]
    if len(found) != 1:
        sys.exit(f"fork_edits: expected one '{name}' in the project, found {len(found)}")
    return found[0]


def screen(project: dict, name: str) -> dict:
    """The root widget of the page `name`."""
    return named(project["userPages"], name)["components"][0]


def flag(project: dict, name: str) -> None:
    """A boolean the firmware sets and the screens' expressions read as `ui_flags.<name>`."""
    put(named(project["variables"]["structures"], "UIFlags")["fields"],
        {"objID": oid("UIFlags", name), "name": name, "type": "boolean"})


# --- The edits -------------------------------------------------------------------------------------------------------


def refill_notice(project: dict) -> None:
    """What the brew, water and grind pages say while the boiler refill runs (openspec/specs/boiler-refill).

    The panel covers the middle of the page (the brew page's profile name, the water page's temperature and its two
    buttons, the grind page's clock icon at the left) and stays between the side buttons on the rim. The readings
    above it, the warning icons and the bottom button below it stay visible. It takes the taps meant for what it
    covers, so the panel is clickable and the box it is placed in, whose corners show beside the panel's round ones,
    is not.
    """
    name, width, height = "refillNotice", 296, 176
    flag(project, "refilling")
    flag(project, "standby_follows_refill")
    panel = widget(
        "LVGLPanelWidget", (name, "panel"), (0, 0, width, height),
        {"bg_color": "Dark", "border_width": 0, "radius": 30, "pad_top": 0, "pad_bottom": 0, "pad_left": 0, "pad_right": 0},
        flags=NOT_SCROLLABLE, clickable=True,
        children=[
            label((name, "title"), "Refilling boiler", "MONTSERRAT_24", -52, width),
            label((name, "valve"), "Keep the steam valve closed", "MONTSERRAT_18", -4, width),
            label((name, "standby"), "Standby follows", "MONTSERRAT_18", 46, width, hidden="!ui_flags.standby_follows_refill"),
        ],
    )
    put(project["userWidgets"], user_widget(name, width, height, panel))
    for page in ("Brew", "Water", "Grind"):
        put(screen(project, f"{page}Screen")["children"],
            placed(name, (name, page), (0, -30, width, height), flags=NOT_SCROLLABLE, clickable=False,
                   identifier=f"{page.lower()}RefillNotice", hidden="!ui_flags.refilling"))


EDITS = [refill_notice]


def edited(text: str) -> str:
    """The project `text` with every fork edit, as Studio writes it: no newline at the end."""
    project = json.loads(text)
    for edit in EDITS:
        edit(project)
    return json.dumps(project, indent=2, ensure_ascii=False)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--check", action="store_true", help="change nothing; exit 1 if the project lacks an edit")
    parser.add_argument("--upstream", metavar="COMMIT", help="with --check: the commit whose project the fork's is made from")
    args = parser.parse_args()
    if args.upstream and not args.check:
        parser.error("--upstream goes with --check")
    before = PROJECT.read_text(encoding="utf-8")
    after = edited(before)
    if args.check and args.upstream:
        theirs = subprocess.run(["git", "show", f"{args.upstream}:{PROJECT.relative_to(REPO).as_posix()}"], cwd=REPO,
                                stdout=subprocess.PIPE, check=True).stdout.decode("utf-8")
        if edited(theirs) != before:
            print(f"fork_edits: the project is not {args.upstream}'s plus this script's edits: something else changed it",
                  file=sys.stderr)
            return 1
    if after == before:
        print("fork_edits: the project has every fork edit" + (f", and nothing else since {args.upstream}" if args.upstream else ""))
        return 0
    if args.check:
        print("fork_edits: the project is not what this script makes of it; run it without --check", file=sys.stderr)
        return 1
    PROJECT.write_text(after, encoding="utf-8")
    print(f"fork_edits: wrote {PROJECT.relative_to(REPO)}; now run scripts/eez/regenerate.py")
    return 0


if __name__ == "__main__":
    sys.exit(main())
