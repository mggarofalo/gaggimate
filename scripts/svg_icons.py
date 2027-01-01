#!/usr/bin/env python3
"""Makes the fork's own icon images for the touch screen from SVG files.

The generated screens (src/display/ui/default/eez/) carry each icon at the one or two sizes the EEZ project asks for,
as alpha-only images, and LVGL 8.4 draws nothing for a scaled alpha-only image. So an icon the fork draws in code at
another size is rendered here, from the same SVG, and compiled in as an image of its own.

    scripts/svg_icons.py              # writes every file in OUTPUTS
    scripts/svg_icons.py --check      # exits 1 if a file is not what this would write (CI runs it)
    scripts/svg_icons.py --self-test  # renders upstream's icons at upstream's sizes and compares with upstream's images

To add an icon, edit OUTPUTS and run it. To change a size, change it in the header that lays the icon out (the
script reads it from there, so it is written down once) and run it. Python standard library only, and the same bytes on every machine: the renderer below
is the whole pipeline. It knows the part of SVG these icons use: `path` elements in one viewBox, filled, with the
commands M L H V C S A Z, optionally inside plain `g` groups. It stops with an error on anything else.
"""

import argparse
import math
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
GENERATED_IMAGES = ROOT / "src" / "display" / "ui" / "default" / "eez" / "images"
SAMPLES = 16  # sub-rows a pixel; 16 rows of exact horizontal cover give every one of the 256 alpha steps
CURVE_STEPS = 24  # straight pieces a curve is cut into
GRID = 65536  # outline points are snapped to 1/GRID of a viewBox unit

# ---- SVG paths to polygons -------------------------------------------------------------------------------------

NUMBER = re.compile(r"[-+]?(?:\d*\.\d+|\d+\.?)(?:[eE][-+]?\d+)?")
ARITY = {"M": 2, "L": 2, "H": 1, "V": 1, "C": 6, "S": 4, "A": 7, "Z": 0}


def tokens(d):
    """Yields (command, [numbers]) once per repetition of each command in a path's `d`."""
    position, command = 0, None
    while True:
        while position < len(d) and d[position] in " ,\t\r\n":
            position += 1
        if position == len(d):
            return
        if d[position].isalpha():
            command = d[position]
            position += 1
            if command.upper() not in ARITY:
                raise SystemExit(f"path command {command!r} is not supported")
            if command.upper() == "Z":
                yield command, []
            continue
        if command is None or command.upper() == "Z":
            raise SystemExit(f"a number where a command was expected, at {position} in {d[:40]!r}...")
        values = []
        for index in range(ARITY[command.upper()]):
            while d[position] in " ,\t\r\n":
                position += 1
            if command.upper() == "A" and index in (3, 4):  # the two flags are one digit each, often run together
                if d[position] not in "01":
                    raise SystemExit(f"an arc flag that is not 0 or 1, at {position}")
                values.append(float(d[position]))
                position += 1
                continue
            match = NUMBER.match(d, position)
            if not match:
                raise SystemExit(f"a number was expected at {position} in {d[:40]!r}...")
            values.append(float(match.group()))
            position = match.end()
        yield command, values
        if command == "M":  # further pairs after a moveto are linetos
            command = "L"
        elif command == "m":
            command = "l"


def cubic(p0, p1, p2, p3):
    for step in range(1, CURVE_STEPS + 1):
        t = step / CURVE_STEPS
        u = 1 - t
        yield (u * u * u * p0[0] + 3 * u * u * t * p1[0] + 3 * u * t * t * p2[0] + t * t * t * p3[0],
               u * u * u * p0[1] + 3 * u * u * t * p1[1] + 3 * u * t * t * p2[1] + t * t * t * p3[1])


def arc(p0, rx, ry, rotation, large, sweep, p1):
    """An elliptical arc as points, by the conversion in the SVG specification (implementation notes, F.6.5)."""
    if p0 == p1:
        return
    if rx == 0 or ry == 0:
        yield p1
        return
    rx, ry = abs(rx), abs(ry)
    phi = math.radians(rotation)
    cos_phi, sin_phi = math.cos(phi), math.sin(phi)
    dx, dy = (p0[0] - p1[0]) / 2, (p0[1] - p1[1]) / 2
    x1, y1 = cos_phi * dx + sin_phi * dy, -sin_phi * dx + cos_phi * dy
    scale = x1 * x1 / (rx * rx) + y1 * y1 / (ry * ry)
    if scale > 1:
        rx, ry = rx * math.sqrt(scale), ry * math.sqrt(scale)
    numerator = rx * rx * ry * ry - rx * rx * y1 * y1 - ry * ry * x1 * x1
    denominator = rx * rx * y1 * y1 + ry * ry * x1 * x1
    factor = math.sqrt(max(0.0, numerator / denominator)) * (-1 if large == sweep else 1)
    cx1, cy1 = factor * rx * y1 / ry, -factor * ry * x1 / rx
    cx = cos_phi * cx1 - sin_phi * cy1 + (p0[0] + p1[0]) / 2
    cy = sin_phi * cx1 + cos_phi * cy1 + (p0[1] + p1[1]) / 2
    start = math.atan2((y1 - cy1) / ry, (x1 - cx1) / rx)
    extent = math.atan2((-y1 - cy1) / ry, (-x1 - cx1) / rx) - start
    if sweep and extent < 0:
        extent += 2 * math.pi
    elif not sweep and extent > 0:
        extent -= 2 * math.pi
    for step in range(1, CURVE_STEPS + 1):
        angle = start + extent * step / CURVE_STEPS
        x, y = rx * math.cos(angle), ry * math.sin(angle)
        yield (cos_phi * x - sin_phi * y + cx, sin_phi * x + cos_phi * y + cy)
    # the last point is p1 up to rounding; the caller continues from p1 itself


def polygons(d):
    """The closed outlines of one path, in the path's own units. An open subpath is closed, as a fill does."""
    outlines, points = [], []
    current = start = (0.0, 0.0)
    control = None  # the second control point of the last C or S, for S
    for command, v in tokens(d):
        relative = command.islower()
        kind = command.upper()
        ox, oy = current if relative else (0.0, 0.0)
        if kind == "M":
            if len(points) > 1:
                outlines.append(points)
            current = start = (ox + v[0], oy + v[1])
            points = [current]
        elif kind == "L":
            current = (ox + v[0], oy + v[1])
            points.append(current)
        elif kind == "H":
            current = ((current[0] if relative else 0.0) + v[0], current[1])
            points.append(current)
        elif kind == "V":
            current = (current[0], (current[1] if relative else 0.0) + v[0])
            points.append(current)
        elif kind in ("C", "S"):
            if kind == "C":
                first = (ox + v[0], oy + v[1])
                v = v[2:]
            else:
                first = (2 * current[0] - control[0], 2 * current[1] - control[1]) if control else current
            second, end = (ox + v[0], oy + v[1]), (ox + v[2], oy + v[3])
            points.extend(cubic(current, first, second, end))
            current = end
            control = second
            continue
        elif kind == "A":
            end = (ox + v[5], oy + v[6])
            points.extend(arc(current, v[0], v[1], v[2], v[3] != 0, v[4] != 0, end))
            points[-1] = end
            current = end
        elif kind == "Z":
            if len(points) > 1:
                outlines.append(points)
            current = start
            points = [current]
        control = None
    if len(points) > 1:
        outlines.append(points)
    return outlines


def read_svg(path, quarter_turns=0):
    """(viewBox width, outlines) of an SVG made of filled paths only, turned clockwise by quarter turns."""
    text = path.read_text()
    elements = set(re.findall(r"<([A-Za-z]\w*)", text))
    if elements - {"svg", "g", "path"}:
        raise SystemExit(f"{path}: elements other than path are not supported: {sorted(elements - {'svg', 'g', 'path'})}")
    for attribute in ("transform", "fill-rule", "clip-rule", "stroke"):
        if re.search(rf'\b{attribute}="', text):
            raise SystemExit(f"{path}: the attribute {attribute} is not supported")
    box = re.search(r'viewBox="\s*0[ ,]+0[ ,]+([\d.]+)[ ,]+([\d.]+)\s*"', text)
    if not box or box.group(1) != box.group(2):
        raise SystemExit(f"{path}: needs a square viewBox that starts at 0 0")
    outlines = []
    for d in re.findall(r'<path\b[^>]*?\sd="([^"]*)"', text):
        outlines.extend(polygons(d))
    if not outlines:
        raise SystemExit(f"{path}: no path")
    side = float(box.group(1))
    # Arcs go through the platform's sin and cos, whose last bit can differ between machines. Snapping every point to
    # a fine grid takes that bit away, and everything after this is arithmetic that rounds the same everywhere.
    outlines = [[(round(x * GRID) / GRID, round(y * GRID) / GRID) for x, y in outline] for outline in outlines]
    for _ in range(quarter_turns % 4):
        outlines = [[(side - y, x) for x, y in outline] for outline in outlines]
    return side, outlines


# ---- polygons to alpha -----------------------------------------------------------------------------------------


def render(svg, size):
    """The SVG filled (non-zero rule) on a size x size grid: bytes of alpha, row by row."""
    box, outlines = svg
    scale = size / box
    edges = []  # (y of the upper end, y of the lower end, x at the upper end, dx/dy, direction)
    for outline in outlines:
        for (x0, y0), (x1, y1) in zip(outline, outline[1:] + outline[:1]):
            x0, y0, x1, y1 = x0 * scale, y0 * scale, x1 * scale, y1 * scale
            if y0 == y1:
                continue
            if y0 < y1:
                edges.append((y0, y1, x0, (x1 - x0) / (y1 - y0), 1))
            else:
                edges.append((y1, y0, x1, (x0 - x1) / (y0 - y1), -1))
    cover = [0.0] * (size * size)
    for row in range(size * SAMPLES):
        y = (row + 0.5) / SAMPLES
        crossings = sorted((x + (y - top) * slope, direction) for top, bottom, x, slope, direction in edges
                           if top <= y < bottom)
        winding, left = 0, 0.0
        base = (row // SAMPLES) * size
        for x, direction in crossings:
            if winding != 0 and x > left:  # inside from `left` to `x`
                a, b = max(0.0, left), min(float(size), x)
                for pixel in range(int(a), min(size, int(math.ceil(b)))):
                    cover[base + pixel] += min(b, pixel + 1) - max(a, pixel)
            winding += direction
            left = x
    return bytes(min(255, int(value * 255 / SAMPLES + 0.5)) for value in cover)


# ---- the files -------------------------------------------------------------------------------------------------


def constant(header, name):
    """The value of `constexpr int NAME = N;` in a header, so a size is written down in one place."""
    match = re.search(rf"constexpr int {name} = (\d+);", (ROOT / header).read_text())
    if not match:
        raise SystemExit(f"{header}: no constexpr int {name}")
    return int(match.group(1))


def page_icon_sizes():
    model = "src/display/ui/default/HomeControlsModel.h"
    return [("", constant(model, "PAGE_ICON_SIZE")), ("_shown", constant(model, "PAGE_ICON_SIZE_SHOWN"))]


def generated_size(name):
    """The side of one of upstream's generated images, which are square."""
    text = (GENERATED_IMAGES / f"ui_image_{name}.c").read_text()
    width, height = re.search(r"\.header\.w = (\d+),", text), re.search(r"\.header\.h = (\d+),", text)
    if not width or not height or width.group(1) != height.group(1):
        raise SystemExit(f"ui_image_{name}.c: no square image")
    return int(width.group(1))


def warning_row_icon_sizes():
    # The generated warning row's own icons are this size, and ours sit among them.
    return [("", generated_size("light_switch_off_20x20"))]


# One entry per pair of files: the stem (NAME.c and NAME.h beside each other), what the icons are for, the sizes each
# icon is made at as (suffix of the name in C, pixels), and the icons as (name in C, SVG, quarter turns clockwise).
OUTPUTS = [
    {
        "stem": "src/display/ui/default/page_icons",
        "about": "The page icons above each mode page's title (openspec/specs/home-controls): the menu's mode icons, at the\n"
                 "// size of a page that is not shown and, `_shown`, of the one that is.",
        "sizes": page_icon_sizes,
        "icons": [
            ("page_icon_grind", "eez-ui/icons/coffee-bean.svg", 0),
            ("page_icon_water", "eez-ui/icons/raindrops.svg", 0),
            ("page_icon_brew", "eez-ui/icons/mug-hot-alt.svg", 0),
            ("page_icon_steam", "eez-ui/icons/wind.svg", 1),  # the menu's steam icon is the wind turned upright
        ],
    },
    {
        "stem": "src/display/ui/default/warning_icons",
        "about": "Icons for the warnings the generated warning row has none for (WarningRowIcons.cpp), at the size of the\n"
                 "// row's own icons. The SVG files are the ones the web UI shows for the same warnings.",
        "sizes": warning_row_icon_sizes,
        "icons": [
            ("warning_icon_steam_valve", "web/src/assets/warnings/steam-valve.svg", 0),
        ],
    },
]

NOTICE = "// Made by scripts/svg_icons.py from the SVG files named below. Do not edit: change the script's table, or the\n" \
         "// size where it is defined, and run the script.\n"


def files(output):
    """{path: text} of one entry's .c and .h."""
    stem = pathlib.PurePosixPath(output["stem"])
    guard = stem.name.upper() + "_H"
    sizes = output["sizes"]()
    header = [NOTICE, f"// {output['about']}\n", f"#ifndef {guard}\n#define {guard}\n\n#include <lvgl.h>\n\n",
              "#ifdef __cplusplus\nextern \"C\" {\n#endif\n\n"]
    for suffix, size in sizes:
        header.append(f"#define {stem.name.upper()}_SIZE{suffix.upper()} {size} // pixels, both ways\n")
    header.append("\n")
    source = [NOTICE, f"// {output['about']}\n", f"#include \"{stem.name}.h\"\n"]
    for name, svg_path, quarter_turns in output["icons"]:
        svg = read_svg(ROOT / svg_path, quarter_turns)
        for suffix, size in sizes:
            symbol = name + suffix
            alpha = render(svg, size)
            origin = f"{svg_path}{', turned' if quarter_turns else ''}, {size} px"
            header.append(f"extern const lv_img_dsc_t {symbol}; // {origin}\n")
            source.append(f"\n// {origin}\nstatic const uint8_t {symbol}_map[] = {{\n")
            for row in range(size):
                source.append("    " + " ".join(f"0x{value:02x}," for value in alpha[row * size:(row + 1) * size]) + "\n")
            source.append("};\n\n" + f"const lv_img_dsc_t {symbol} = {{\n"
                          "    .header.cf = LV_IMG_CF_ALPHA_8BIT,\n    .header.always_zero = 0,\n    .header.reserved = 0,\n"
                          f"    .header.w = {size},\n    .header.h = {size},\n    .data_size = {size * size},\n"
                          f"    .data = {symbol}_map,\n}};\n")
    header.append(f"\n#ifdef __cplusplus\n}}\n#endif\n\n#endif // {guard}\n")
    return {ROOT / f"{stem}.h": "".join(header), ROOT / f"{stem}.c": "".join(source)}


def generated_alpha(name):
    """The alpha bytes of one of upstream's generated images."""
    text = (GENERATED_IMAGES / f"ui_image_{name}.c").read_text()
    body = text[text.index("_map[] = {"):]
    return bytes(int(value, 16) for value in re.findall(r"0x([0-9a-fA-F]{2})", body[:body.index("};")]))


# Upstream's icons at upstream's sizes: what the renderer must reproduce. Inkscape made the originals.
SELF_TEST = [  # (SVG, generated image, size, quarter turns)
    ("coffee-bean", "coffee_bean_80x80", 80, 0), ("raindrops", "raindrops_80x80", 80, 0),
    ("mug-hot-alt", "mug_hot_alt_80x80", 80, 0), ("wind", "wind_80x80", 80, 1), ("wind", "wind_40x40", 40, 1),
    ("power", "power_40x40", 40, 0), ("settings", "settings_40x40", 40, 0),
    ("light-switch-off", "light_switch_off_20x20", 20, 0), ("raindrops-filled", "raindrops_filled_20x20", 20, 0),
    ("tint-slash", "tint_slash_20x20", 20, 0), ("broom", "broom", 20, 0),
]
MEAN_LIMIT, WORST_LIMIT = 1.5, 32  # of 255: the average difference a pixel, and the largest single one


def self_test():
    failed = False
    for svg_name, image_name, size, quarter_turns in SELF_TEST:
        ours = render(read_svg(ROOT / "eez-ui" / "icons" / f"{svg_name}.svg", quarter_turns), size)
        theirs = generated_alpha(image_name)
        if len(theirs) != len(ours):
            print(f"FAIL {image_name}: {len(theirs)} bytes, expected {len(ours)}")
            failed = True
            continue
        differences = [abs(a - b) for a, b in zip(ours, theirs)]
        mean, worst = sum(differences) / len(differences), max(differences)
        ok = mean <= MEAN_LIMIT and worst <= WORST_LIMIT
        failed = failed or not ok
        print(f"{'ok  ' if ok else 'FAIL'} {image_name}: mean difference {mean:.2f}, largest {worst}")
    return 1 if failed else 0


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    group = parser.add_mutually_exclusive_group()
    group.add_argument("--check", action="store_true", help="write nothing; exit 1 if a file is out of date")
    group.add_argument("--self-test", action="store_true", help="compare the renderer with upstream's images")
    args = parser.parse_args()
    if args.self_test:
        return self_test()
    stale = []
    for output in OUTPUTS:
        for path, text in files(output).items():
            if path.exists() and path.read_text() == text:
                continue
            stale.append(path.relative_to(ROOT))
            if not args.check:
                path.write_text(text)
                print(f"wrote {path.relative_to(ROOT)}")
    if args.check and stale:
        print("out of date, run scripts/svg_icons.py: " + ", ".join(str(path) for path in stale))
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
