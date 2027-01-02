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
import base64
import json
import math
import struct
import subprocess
import sys
import uuid
import zlib
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO / "scripts"))
import svg_icons  # noqa: E402  the renderer that reproduces upstream's icon images from their SVG files
PROJECT = REPO / "eez-ui" / "gaggimate.eez-project"
NAMESPACE = uuid.UUID("6f1d8a52-3c0b-4e57-9a64-2d7b1c5e8f03")  # this fork's objects; any fixed value

# LVGL's flags for a new object, as Studio writes them (CLICKABLE is a field of its own).
DEFAULT_FLAGS = (
    "CLICK_FOCUSABLE|GESTURE_BUBBLE|PRESS_LOCK|SCROLLABLE|SCROLL_CHAIN_HOR|SCROLL_CHAIN_VER|SCROLL_ELASTIC"
    "|SCROLL_MOMENTUM|SCROLL_WITH_ARROW|SNAPPABLE"
)
NOT_SCROLLABLE = DEFAULT_FLAGS.replace("|SCROLLABLE", "")
BUTTON_FLAGS = NOT_SCROLLABLE.replace("|SCROLL_WITH_ARROW", "|SCROLL_ON_FOCUS|SCROLL_WITH_ARROW")  # LVGL's, for a button


def oid(*path: str) -> str:
    """The id of the fork object at `path`."""
    return str(uuid.uuid5(NAMESPACE, "/".join(path)))


def widget(kind: str, path: tuple, box: tuple, styles: dict, *, flags=DEFAULT_FLAGS, identifier=None, hidden=None,
           clickable=None, children=(), width_unit="px", height_unit="px", events=(), checked=None, disabled=None,
           state_styles=None, **own) -> dict:
    """A widget with its keys in the order Studio writes them.

    `hidden`, `checked` and `disabled` are expressions; `events` are (LVGL event, action) pairs; `state_styles` gives
    the styles of other states than the default, as {"CHECKED": {...}}.
    """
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
        "eventHandlers": [
            {"objID": oid(*path, "on", event), "eventName": event, "handlerType": "action", "action": action, "userData": 0}
            for event, action in events
        ],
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
    }
    if checked:
        out["checkedState"] = checked
    out["checkedStateType"] = "expression" if checked else "literal"
    if disabled:
        out["disabledState"] = disabled
    out["disabledStateType"] = "expression" if disabled else "literal"
    out |= {
        "states": "",
        "localStyles": {"objID": oid(*path, "localStyles"),
                        "definition": {"MAIN": {"DEFAULT": styles} | (state_styles or {})}},
        "group": "",
        "groupIndex": 0,
    }
    return out | own


def label(path: tuple, text: str, font: str, top: int, width: int = 0, **more) -> dict:
    """Text centred `top` px below the middle of its parent: `width` px wide with its lines centred, or as wide as it is."""
    styles = {"align": "CENTER", "text_color": "NiceWhite", "text_font": font}
    if width:
        styles["text_align"] = "CENTER"
    return widget("LVGLLabelWidget", path, (0, top, width, 0), styles, width_unit="px" if width else "content",
                  height_unit="content", text=text, textType="literal", longMode="WRAP", recolor=False, useStaticText=True,
                  **more)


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


def png(alpha: bytes, size: int) -> bytes:
    """A size x size PNG, black, with `alpha` as its alpha channel. Studio writes that channel as the image.

    The pixel data is stored, not compressed: a compressor's output depends on the zlib build, and the project has to
    be the same bytes wherever this runs.
    """
    rows = b"".join(b"\0" + b"".join(b"\0\0\0" + alpha[i:i + 1] for i in range(row * size, (row + 1) * size))
                    for row in range(size))
    if len(rows) > 0xffff:
        sys.exit("fork_edits: an image this large needs more than one stored block")
    stored = b"\x78\x01\x01" + struct.pack("<HH", len(rows), len(rows) ^ 0xffff) + rows + struct.pack(">I", zlib.adler32(rows))

    def chunk(kind: bytes, data: bytes) -> bytes:
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))

    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", size, size, 8, 6, 0, 0, 0))
            + chunk(b"IDAT", stored) + chunk(b"IEND", b""))


def icon_bitmap(name: str, svg: str, size: int, like: dict, quarter_turns: int = 0) -> dict:
    """The SVG file, turned clockwise, as an image of the project with the output settings of upstream's bitmap `like`."""
    alpha = svg_icons.render(svg_icons.read_svg(REPO / svg, quarter_turns), size)
    return {
        "objID": oid("bitmap", name),
        "name": name,
        "image": "data:image/png;base64," + base64.b64encode(png(alpha, size)).decode("ascii"),
        "bpp": like["bpp"],
        "alwaysBuild": like["alwaysBuild"],
        "lvglBinaryOutputFormat": like["lvglBinaryOutputFormat"],  # alpha only
        "lvglDither": like["lvglDither"],
    }


def action(project: dict, name: str) -> None:
    """A function the firmware implements in eez/actions.cpp as `action_<name in snake case>`."""
    put(project["actions"], {"objID": oid("action", name), "components": [], "connectionLines": [], "localVariables": [],
                             "componentGroups": [], "userProperties": [], "name": name, "implementationType": "native"})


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


def child(parent: dict, identifier: str) -> dict:
    """The widget named `identifier` under `parent`."""
    found = [w for w in parent["children"] if w.get("identifier") == identifier]
    for w in parent["children"]:
        if not found and w.get("children"):
            try:
                found = [child(w, identifier)]
            except LookupError:
                pass
    if len(found) != 1:
        raise LookupError(identifier)
    return found[0]


def upstream_widget(project: dict, page: str, identifier: str) -> dict:
    """The widget named `identifier` on `page`: upstream's, or one an earlier edit put there."""
    try:
        return child(screen(project, page), identifier)
    except LookupError:
        sys.exit(f"fork_edits: expected one widget '{identifier}' on {page}")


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


def warning_row(project: dict) -> None:
    """The steam valve reminder's icon in upstream's warning row (openspec/specs/steam-valve-reminder).

    The row is upstream's `warnings` widget, on the brew page and the menu: icons in a centred row, each hidden by an
    expression. Ours goes after the last, at the size of the first, from the SVG the web UI shows for the reminder.
    It is in the text colour and has no amber or red state: a reminder is not a fault (display/core/WarningPolicy.h).
    If it ever becomes a condition it needs a Warn and an Error field, as upstream's icons have.
    """
    put(named(project["variables"]["structures"], "Warnings")["fields"],
        {"objID": oid("Warnings", "steamValveReminder"), "name": "steamValveReminder", "type": "boolean"})
    row = named(project["userWidgets"], "warnings")["components"][0]["children"]
    theirs = row[0]
    size = theirs["width"]
    bitmap = f"steam-valve-{size}x{size}"
    put(project["bitmaps"],
        icon_bitmap(bitmap, "web/src/assets/warnings/steam-valve.svg", size, named(project["bitmaps"], theirs["image"])))
    put(row, widget(
        "LVGLImageWidget", ("warnings", "steamValve"), (0, 0, size, size),
        {"img_recolor": "NiceWhite", "img_recolor_opa": 255},
        flags=theirs["widgetFlags"], identifier="steamValve", hidden="!warnings.steamValveReminder",
        width_unit="content", height_unit="content",
        image=bitmap, setPivot=False, pivotX=0, pivotY=0, zoom=256, angle=0, innerAlign="CENTER", sizeMode="VIRTUAL",
        value=0, valueType="literal", previewValue=0))


def flush_prompt(project: dict) -> None:
    """The "Flush" answer on the brew page's confirm step, and the flush caution on its own (openspec/specs/flush-from-confirm).

    Upstream's confirm step (`confirmDialog`) has a title, the list and a row with back and start. While a flush is
    offered it gains a "Flush" button between the two and a caution above the row, and back and start move apart: they
    keep upstream's places and are shifted by SPREAD px in their checked state, which the flag drives. That state is
    the one thing here that is set on a widget of upstream's, not added after one.

    The caution on its own is a disc the size of the confirm step with its title and row in the same places, all read
    from upstream's widgets. It comes after the refill notice on the brew page, so it covers it.
    """
    SPREAD = 45  # how far back and start move out to make room for "Flush"
    BUTTON = (96, 40)
    flag(project, "flush_offered")  # the confirm step is up and lists "Flush recommended"
    flag(project, "flush_prompt")   # the caution on its own is up
    action(project, "onFlushConfirm")
    action(project, "onFlushBack")

    dialog = upstream_widget(project, "BrewScreen", "confirmDialog")
    back, start = child(dialog, "confirmBackButton"), child(dialog, "confirmIgnoreButton")
    title = dialog["children"][0]
    row, size = back["top"], dialog["width"]
    for button, shift in ((back, -SPREAD), (start, SPREAD)):
        state, style = "ui_flags.flush_offered", {"translate_x": shift}
        main = button["localStyles"]["definition"]["MAIN"]
        if button.get("checkedState", state) != state or main.get("CHECKED", style) != style:
            sys.exit(f"fork_edits: upstream's {button['identifier']} has a checked state of its own; the flush answer "
                     "needs another way to move it")
        button["checkedState"] = state
        button["checkedStateType"] = "expression"
        main["CHECKED"] = style

    def flush_button(path: tuple, left: int, **more) -> dict:
        return widget(
            "LVGLButtonWidget", path, (left, row, *BUTTON),
            {"align": "CENTER", "radius": BUTTON[1] // 2, "bg_opa": 0, "shadow_width": 0, "border_width": 2,
             "border_color": "NiceWhite"},
            flags=BUTTON_FLAGS, clickable=True, events=[("PRESSED", "onFlushConfirm")],
            children=[label((*path, "label"), "Flush", "MONTSERRAT_18", 0)], **more)

    put(dialog["children"], flush_button(("confirmDialog", "flush"), 0, identifier="confirmFlushButton",
                                         hidden="!ui_flags.flush_offered"))
    put(dialog["children"], label(("confirmDialog", "caution"), "Drip tray in place, no portafilter", "MONTSERRAT_14", 94,
                                  identifier="confirmFlushCaution", hidden="!ui_flags.flush_offered"))

    name = "flushPrompt"
    put(screen(project, "BrewScreen")["children"], widget(
        "LVGLPanelWidget", (name,), (0, 0, size, size),
        {"align": "CENTER", "bg_color": "Dark", "border_width": 0, "radius": size // 2, "pad_top": 0, "pad_bottom": 0,
         "pad_left": 0, "pad_right": 0},
        flags=NOT_SCROLLABLE, clickable=True, identifier=name, hidden="!ui_flags.flush_prompt",
        children=[
            label((name, "title"), "Flush", "MONTSERRAT_24", title["top"]),
            label((name, "sentence"), "Make sure the drip tray is in place and no portafilter is locked in.",
                  "MONTSERRAT_18", 0, 260),
            widget("LVGLImgbuttonWidget", (name, "back"), (-75, row, back["width"], back["height"]),
                   {"align": "CENTER", "img_recolor": "NiceWhite", "img_recolor_opa": 255},
                   flags=back["widgetFlags"], clickable=True, identifier="flushPromptBackButton",
                   events=[("CLICKED", "onFlushBack")], width_unit=back["widthUnit"], imageReleased=back["imageReleased"]),
            flush_button((name, "flush"), 30, identifier="flushPromptFlushButton"),
        ]))


HOME_PAGES = ("Grind", "Water", "Brew", "Steam")  # the mode pages, in page order from the left
GLASS = 480  # the round display, both ways


def home_layout(project: dict) -> dict:
    """Where the side buttons sit on the mode pages, and how far in the ring of dial ticks reaches.

    The buttons sit on a rail, a circle inside the ticks: adjust at 3 o'clock, profile one step above it and standby
    one step below, flush at 9 o'clock. This is the one place that says where: change RAIL_RADIUS or RAIL_STEP_DEG
    here and run the script, which stops if a button would then touch the ticks, another button or the start control.
    """
    RAIL_RADIUS = 158  # centre of each side button, from the centre of the glass
    RAIL_STEP_DEG = 36  # between neighbouring side buttons
    TARGET = 64  # a button as touched, across
    centre = GLASS // 2

    def on_rail(steps: float) -> tuple:
        angle = math.radians(steps * RAIL_STEP_DEG)
        return (math.floor(centre + RAIL_RADIUS * math.cos(angle) + 0.5),
                math.floor(centre + RAIL_RADIUS * math.sin(angle) + 0.5))

    places = {"Profile": on_rail(-1), "Adjust": on_rail(0), "Standby": on_rail(1), "Flush": on_rail(180 / RAIL_STEP_DEG)}

    # The ring of ticks is drawn by action_on_meter_draw (eez/actions.cpp) inside the dials' meter: half the meter,
    # less LVGL's default padding and border for it (16 and 2), less 2, less the tick's length.
    meter = named(project["userWidgets"], "dials")["components"][0]
    scale = meter["scales"][0]
    if (meter["type"], meter["width"], meter["height"], scale["minorTickLength"]) != ("LVGLMeterWidget", 500, 500, 25):
        sys.exit("fork_edits: upstream's dial meter changed; measure where its ticks end and correct home_layout")
    ticks_inner = meter["width"] // 2 - 16 - 2 - 2 - scale["minorTickLength"]  # 205, from the centre of the glass
    start = upstream_widget(project, "BrewScreen", "startButton")  # centred in a centred box, `top` below the middle
    start_at = (centre + start["left"], centre + start["top"])
    for name, where in places.items():
        if math.dist(where, (centre, centre)) + TARGET / 2 > ticks_inner - 10:
            sys.exit(f"fork_edits: the {name} button would come within 10 px of the dial ticks")
        if any(other != where and math.dist(where, other) < TARGET + 30 for other in places.values()):
            sys.exit(f"fork_edits: the {name} button would come within 30 px of another")
    if math.dist(places["Standby"], start_at) < 130:
        sys.exit("fork_edits: the standby button would come within 130 px of the start control")
    return {"places": places, "target": TARGET, "ticks_inner": ticks_inner}


def home_controls(project: dict) -> None:
    """The side buttons on the mode pages (openspec/specs/home-controls), where home_layout puts them.

    Standby is on every mode page, the other three on the brew page. The firmware says when the controls show, when
    those that wait for a process are off, and when Flush is amber (HomeControlsModel.h); the looks are the styles of
    the checked and the disabled state here.
    """
    BUTTON = 60               # a button as drawn, across
    CAPTION_GAP = 14          # from a button's lower edge to the middle of its caption
    OFF_OPA = 76              # a control that waits: 30 %
    layout = home_layout(project)
    TARGET, centre = layout["target"], GLASS // 2

    # name: (glyph, action, caption, waits for a process to end: HomeControlsModel.h's look() must say the same)
    buttons = {
        "Profile": ("dropdown-bar-40x40", "onProfileSelect", None, True),
        "Adjust": ("settings-40x40", "onProfileSettings", None, True),
        "Standby": ("power-40x40", "onStandby", None, False),
        "Flush": ("raindrops-filled-20x20", "onFlushAsk", "Flush", True),
    }

    flag(project, "home_controls")          # the side buttons show
    flag(project, "home_controls_waiting")  # a process runs: all but standby are off
    flag(project, "flush_amber")            # a flush is recommended and Flush is live
    action(project, "onFlushAsk")

    def button(page: str, name: str) -> list:
        (x, y), (glyph, does, caption, waits) = layout["places"][name], buttons[name]
        path = ("homeControls", page, name)
        amber = "ui_flags.flush_amber" if name == "Flush" else None
        waiting = "ui_flags.home_controls_waiting" if waits else None
        # Drawn 60 px across inside the 64 px it is touched in.
        shrink = (BUTTON - TARGET) // 2
        out = [widget(
            "LVGLPanelWidget", path, (x - TARGET // 2, y - TARGET // 2, TARGET, TARGET),
            {"bg_color": "CardShade", "bg_opa": 255, "border_color": "BorderShade", "border_width": 2, "radius": BUTTON // 2,
             "pad_top": 0, "pad_bottom": 0, "pad_left": 0, "pad_right": 0, "transform_width": shrink,
             "transform_height": shrink},
            flags=NOT_SCROLLABLE, clickable=True, identifier=f"{page.lower()}{name}Button", events=[("CLICKED", does)],
            checked=amber, disabled=waiting,
            state_styles={"PRESSED": {"bg_color": "BorderShade"}}
            | ({"CHECKED": {"border_color": "Warning"}} if amber else {})
            | ({"DISABLED": {"opa": OFF_OPA}} if waiting else {}),
            children=[widget(
                "LVGLImageWidget", (*path, "glyph"), (0, 0, 0, 0),
                {"align": "CENTER", "img_recolor": "NiceWhite", "img_recolor_opa": 255},
                flags="ADV_HITTEST|" + DEFAULT_FLAGS, width_unit="content", height_unit="content", checked=amber,
                state_styles={"CHECKED": {"img_recolor": "Warning"}} if amber else None,
                image=glyph, setPivot=False, pivotX=0, pivotY=0, zoom=256, angle=0, innerAlign="CENTER",
                sizeMode="VIRTUAL", value=0, valueType="literal", previewValue=0)])]
        if caption:
            text = label((*path, "caption"), caption, "MONTSERRAT_14", y + BUTTON // 2 + CAPTION_GAP - centre,
                         identifier=f"{page.lower()}{name}Caption", checked=amber, disabled=waiting,
                         state_styles={"CHECKED": {"text_color": "Warning"}, "DISABLED": {"opa": OFF_OPA}})
            text["left"] = x - centre
            text["localStyles"]["definition"]["MAIN"]["DEFAULT"]["text_color"] = "SemiDark"
            out.append(text)
        return out

    for page in HOME_PAGES:
        names = ("Profile", "Adjust", "Standby", "Flush") if page == "Brew" else ("Standby",)
        put(screen(project, f"{page}Screen")["children"], widget(
            "LVGLContainerWidget", ("homeControls", page), (0, 0, GLASS, GLASS), {},
            flags=NOT_SCROLLABLE, clickable=False, identifier=f"{page.lower()}HomeControls",
            hidden="!ui_flags.home_controls",
            children=[w for name in names for w in button(page, name)]))

    # The brew page's two icons beside the profile's name, which the profile and adjust buttons replace: hidden, and
    # the name centred in the room they leave.
    for identifier in ("profileSelectButton", "settingsButton"):
        theirs = upstream_widget(project, "BrewScreen", identifier)
        if theirs.get("hiddenFlagType") != "literal" or theirs.get("hiddenFlag", False) not in (False, True):
            sys.exit(f"fork_edits: upstream's {identifier} is hidden by a rule of its own now; see home_controls")
        theirs["hiddenFlag"] = True
    name_style = upstream_widget(project, "BrewScreen", "profileName")["localStyles"]["definition"]["MAIN"]["DEFAULT"]
    if name_style.get("text_align", "CENTER") != "CENTER":
        sys.exit("fork_edits: upstream's profileName has a text alignment of its own now; see home_controls")
    name_style["text_align"] = "CENTER"


def theme_color(project: dict, name: str, value) -> None:
    """A colour of every theme, after upstream's: `value(theme's colours by name)` gives its "#rrggbb"."""
    put(project["colors"], {"objID": oid("color", name), "name": name})
    names = [color["name"] for color in project["colors"]]
    for theme in project["themes"]:
        theirs = dict(zip(names, theme["colors"]))
        theme["colors"] = theme["colors"][:names.index(name)] + [value(theirs)]


def mixed(ink: str, paper: str, share: int) -> str:
    """`share` of 255 of `ink` over `paper`, as LVGL mixes two colours on the 16-bit display (lv_color_mix).

    The result is written so that lv_color_hex gives that 16-bit colour back exactly.
    """
    def rgb565(color: str) -> int:
        r, g, b = (int(color[i:i + 2], 16) for i in (1, 3, 5))
        return (r >> 3) << 11 | (g >> 2) << 5 | b >> 3

    def spread(c: int) -> int:
        return (c | c << 16) & 0x7E0F81F

    ratio = (share + 4) >> 3
    fg, bg = spread(rgb565(ink)), spread(rgb565(paper))
    result = ((((fg - bg) * ratio) >> 5) + bg) & 0x7E0F81F
    c = (result >> 16 | result) & 0xFFFF
    return f"#{(c >> 11) << 3:02x}{(c >> 5 & 0x3F) << 2:02x}{(c & 0x1F) << 3:02x}"


def page_icons(project: dict) -> None:
    """The page icons above each mode page's title (openspec/specs/home-controls).

    One icon per page a swipe offers, in page order, as a centred row in the page's box of home controls: the shown
    page's in the text colour and 30 px, the others grey and 24 px, all darker while something runs. A page's own icon
    is always the shown one, so each page's row is fixed but for which slots show; a hidden slot takes no room, which
    keeps the row centred. They take no touches.
    """
    PAGE_ICONS_Y = 68         # the middle of the row, between the readouts and the title
    PAGE_ICON_PITCH = 40      # between icon centres
    PAGE_ICON, PAGE_ICON_SHOWN = 24, 30  # a page's icon, and the shown page's: 25 % larger
    svgs = {  # the SVG of the menu's icon, and quarter turns clockwise
        "Grind": ("eez-ui/icons/coffee-bean.svg", 0),
        "Water": ("eez-ui/icons/raindrops.svg", 0),
        "Brew": ("eez-ui/icons/mug-hot-alt.svg", 0),
        "Steam": ("eez-ui/icons/wind.svg", 1),  # the menu's steam icon is the wind turned upright
    }
    # A page is offered as the menu offers it (mode_menu::offered in display/core/ModeMenu.h; the generated menu hides
    # its Grind and Water icons by the same two facts).
    not_offered = {"Grind": "!system.grind_available", "Water": "system.dual_boiler"}

    # Clearances: inside the ring of ticks and clear of the side buttons' touch areas, however many pages there are.
    layout, centre = home_layout(project), GLASS // 2
    half_diagonal = PAGE_ICON_SHOWN * math.sqrt(2) / 2
    for count in range(2, len(HOME_PAGES) + 1):
        for index in range(count):
            at = (centre - (count - 1) * PAGE_ICON_PITCH // 2 + index * PAGE_ICON_PITCH, PAGE_ICONS_Y)
            if math.dist(at, (centre, centre)) + half_diagonal > layout["ticks_inner"]:
                sys.exit("fork_edits: the row of page icons would reach the dial ticks")
            if any(math.dist(at, where) < layout["target"] / 2 + half_diagonal for where in layout["places"].values()):
                sys.exit("fork_edits: the row of page icons would reach a side button")

    # The greys: shares of 255 of the text colour over the background, so every theme has its own.
    for name, share in (("PageIcon", 100), ("PageIconDim", 45), ("PageIconShownDim", 140)):
        theme_color(project, name, lambda theme, share=share: mixed(theme["NiceWhite"], theme["Dark"], share))

    like = named(project["bitmaps"], "power-40x40")  # one of upstream's icons, for its output settings
    for page, (svg, turns) in svgs.items():
        for size in (PAGE_ICON, PAGE_ICON_SHOWN):
            put(project["bitmaps"], icon_bitmap(f"page-{page.lower()}-{size}x{size}", svg, size, like, turns))

    for shown_page in HOME_PAGES:
        path = ("homeControls", shown_page, "pageIcons")
        slots = []
        for page in HOME_PAGES:
            own = page == shown_page
            size = PAGE_ICON_SHOWN if own else PAGE_ICON
            slots.append(widget(
                "LVGLContainerWidget", (*path, page), (0, 0, PAGE_ICON_PITCH, PAGE_ICON_PITCH), {},
                flags=NOT_SCROLLABLE, clickable=False, hidden=not_offered.get(page),
                children=[widget(
                    "LVGLImageWidget", (*path, page, "icon"), (0, 0, 0, 0),
                    {"align": "CENTER", "img_recolor": "NiceWhite" if own else "PageIcon", "img_recolor_opa": 255},
                    flags="ADV_HITTEST|" + DEFAULT_FLAGS, width_unit="content", height_unit="content",
                    identifier=f"{shown_page.lower()}PageIcon{page}", checked="ui_flags.home_controls_waiting",
                    state_styles={"CHECKED": {"img_recolor": "PageIconShownDim" if own else "PageIconDim"}},
                    image=f"page-{page.lower()}-{size}x{size}", setPivot=False, pivotX=0, pivotY=0, zoom=256, angle=0,
                    innerAlign="CENTER", sizeMode="VIRTUAL", value=0, valueType="literal", previewValue=0)]))
        box = upstream_widget(project, f"{shown_page}Screen", f"{shown_page.lower()}HomeControls")  # the fork's own
        put(box["children"], widget(
            "LVGLContainerWidget", path, (0, PAGE_ICONS_Y - PAGE_ICON_PITCH // 2, GLASS, PAGE_ICON_PITCH),
            {"layout": "FLEX", "flex_flow": "ROW", "flex_main_place": "CENTER", "flex_cross_place": "CENTER",
             "flex_track_place": "CENTER", "pad_column": 0},
            flags=NOT_SCROLLABLE, clickable=False, identifier=f"{shown_page.lower()}PageIcons", children=slots))


EDITS = [refill_notice, warning_row, flush_prompt, home_controls, page_icons]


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
