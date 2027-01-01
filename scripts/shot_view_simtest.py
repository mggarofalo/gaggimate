#!/usr/bin/env python3
"""End-to-end check of the radial shot view against the desktop simulator.

Starts the simulator with a fresh data folder, a pro profile and its console (sim/README.md), pulls simulated shots
through the real tap path and reads the view's state (`shotview`) and the pixels of screenshots. Checks that progress
mode is as upstream draws it, that chart mode shows the view and hides the ring gauges and the generated contents,
that a brew the view did not see start is left to the generated screen, that the mode can change while the status
screen is open with no part of the shot lost, that the view's stop control stops a shot and its check
leaves a finished one, that the picture has the rings, the plan and the rim where the spec puts them, that the light
theme repaints it, and that error 4 during a shot puts the standby screen up with nothing of the view on it. The spec
is openspec/specs/shot-view.

    pio run -e display-sim
    scripts/shot_view_simtest.py [--port 8097] [--shots DIR]

Python standard library only. Takes about two minutes. Exits 0 when every check passes. The picture's rules (the
dials, the rescale at 60 s, the plan's re-anchoring) are covered pixel by pixel in test/test_radial_shot, not here.
Set SDL_VIDEODRIVER=dummy to run it without a window.
"""

import argparse
import json
import math
import pathlib
import shutil
import struct
import sys
import tempfile
import time
import urllib.parse

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import client_auth_simtest as sim  # noqa: E402  (the simulator and its console)

check, section = sim.check, sim.section

STANDBY, BREW, STATUS = 1, 2, 3  # SCREEN_ID_* in src/display/ui/default/eez/screens.h
WAKE, PLAY, GENERATED_PAUSE = "240 390", "240 372", "240 370"
PAUSE_BAR = (232, 370)  # a pixel of the generated pause button's left bar, in progress mode

# Pre-infusion by flow that ends early on pressure, then 9 bar, then a decline to 6 bar: 26 s planned, about 21 s run.
PROFILE = {
    "id": "radial", "label": "Radial", "type": "pro", "description": "", "temperature": 93, "dose": 18,
    "favorite": True, "selected": True, "utility": False,
    "phases": [
        {"name": "Preinfusion", "phase": "preinfusion", "valve": 1, "duration": 6, "temperature": 0,
         "transition": {"type": "instant", "target": "time", "duration": 0, "adaptive": False},
         "pump": {"target": "flow", "pressure": 0, "flow": 2},
         "targets": [{"type": "pressure", "operator": "gte", "value": 7.5}]},
        {"name": "Brew", "phase": "brew", "valve": 1, "duration": 12, "temperature": 0,
         "transition": {"type": "instant", "target": "time", "duration": 0, "adaptive": False},
         "pump": {"target": "pressure", "pressure": 9, "flow": 0}},
        {"name": "Decline", "phase": "brew", "valve": 1, "duration": 8, "temperature": 0,
         "transition": {"type": "instant", "target": "time", "duration": 0, "adaptive": False},
         "pump": {"target": "pressure", "pressure": 6, "flow": 0}},
    ],
}

DARK = {"background": 0x131313, "text": 0xFAFAFA, "pressure": 0x2CA4F6, "flow": 0x1FFBA3}
LIGHT = {"background": 0xFAFAFA, "text": 0x131313, "pressure": 0x2A92F6, "flow": 0x0A8F5E}


def mix(a, b, pct):
    return tuple((((a >> s) & 255) * pct + ((b >> s) & 255) * (100 - pct) + 50) // 100 for s in (16, 8, 0))


def rgb(colour):
    return tuple((colour >> s) & 255 for s in (16, 8, 0))


class Picture:
    """A screenshot the simulator wrote (an uncompressed BMP)."""

    def __init__(self, path):
        data = path.read_bytes()
        self.offset, = struct.unpack_from("<I", data, 10)
        self.width, self.height, _, self.bits = struct.unpack_from("<iiHH", data, 18)
        self.data, self.step = data, self.bits // 8
        self.row = (self.width * self.step + 3) & ~3

    def at(self, x, y):
        line = y if self.height < 0 else self.height - 1 - y
        blue, green, red = self.data[self.offset + line * self.row + x * self.step:][:3]
        return red, green, blue

    def polar(self, degrees, radius):
        """The pixel at `degrees` clockwise from 12 o'clock and `radius` from the centre."""
        angle = math.radians(degrees)
        return self.at(int(240 + radius * math.sin(angle)), int(240 - radius * math.cos(angle)))


def near(pixel, colour, tolerance=10):
    """RGB565 loses the low bits, so a colour comes back a little off."""
    want = colour if isinstance(colour, tuple) else rgb(colour)
    return all(abs(a - b) <= tolerance for a, b in zip(pixel, want))


def ring(image, radius):
    """How many of 360 points around the circle of this radius are not the dark background."""
    return sum(not near(image.polar(angle, radius), DARK["background"], 12) for angle in range(360))


def view(device):
    return json.loads(device.console("shotview"))


def wait(device, ms):
    device.console(f"wait {ms}")
    device.console("ui")  # answers when the wait is over


def screen(device):
    return device.ui()["screen"]


def wait_for(device, condition, seconds, step=200):
    deadline = time.time() + seconds
    while time.time() < deadline:
        if condition():
            return True
        wait(device, step)
    return condition()


def picture(device, shots, name):
    """A screenshot as pixels; kept as a PNG in `shots` when given."""
    path = device.workdir / f"{name}.bmp"
    wait(device, 300)
    device.console(f"shot {path}")
    result = Picture(path)
    if shots:
        kept = shots / path.name
        shutil.copy(path, kept)
        sim.to_png(kept)
    return result


def settings(device, **fields):
    status, _ = device.request("POST", "/api/settings", body=urllib.parse.urlencode(fields),
                               headers={"Content-Type": "application/x-www-form-urlencoded"})
    wait(device, 400)
    return status


def start_brew(device):
    if screen(device) == STANDBY:
        device.console("tap " + WAKE)
    wait_for(device, lambda: screen(device) == BREW, 5)
    device.console("tap " + PLAY)
    return wait_for(device, lambda: screen(device) == STATUS, 5)


def tap_control(device):
    state = view(device)
    device.console(f"tap {state['controlX']} {state['controlY']}")


def progress_mode(device, shots):
    section("Progress mode is as upstream draws it")
    check(start_brew(device), "a brew shows the status screen")
    wait(device, 2500)
    state = view(device)
    check(not state["built"] and not state["shown"], "the view is neither built nor shown", state)
    image = picture(device, shots, "progress-mode")
    check(near(image.at(*PAUSE_BAR), DARK["text"], 40), "the generated pause button is drawn", image.at(*PAUSE_BAR))
    check(near(image.polar(135, 150), DARK["background"]), "no ring is drawn", image.polar(135, 150))
    check(ring(image, 215) > 100, "the ring gauges are drawn", ring(image, 215))

    section("A brew the view did not see start is left to the generated screen")
    wait(device, 1500)  # more than 3 s into the brew
    settings(device, statusDisplayMode=1)
    state = view(device)
    check(state["built"] and not state["shown"], "in chart mode the view is built and not shown", state)
    check(not state["dialsHidden"] and not state["contentsHidden"], "and hides nothing", state)
    image = picture(device, shots, "late-chart-mode")
    check(ring(image, 227) > 100, "the generated chart's ring gauges are drawn", ring(image, 227))
    settings(device, statusDisplayMode=0)
    device.console("tap " + GENERATED_PAUSE)
    check(wait_for(device, lambda: screen(device) == BREW, 5), "the generated pause button stops the brew")


def chart_mode(device, shots):
    section("Chart mode shows the view")
    check(settings(device, statusDisplayMode=1) == 200, "the status display mode is set to chart")
    check(start_brew(device), "a brew shows the status screen")
    started = time.time()
    wait(device, 2000)
    state = view(device)
    check(state["built"] and state["shown"], "the view is built and shown", state)
    check(state["dialsHidden"] and state["contentsHidden"], "the ring gauges and the generated contents are hidden", state)
    check(state["running"] and state["stopIsPause"], "the shot runs and the control is the pause", state)
    check(state["periodMs"] == 60000, "a 26 s profile is on the 60 s dial", state["periodMs"])
    check(abs(state["controlX"] - 240) <= 1 and abs(state["controlY"] - 292) <= 1, "the stop control is in the centre", state)
    check(device.ui()["topLayer"] == 0, "nothing is on the top layer")

    wait(device, 6000)
    state = view(device)
    elapsed = (time.time() - started) * 4
    check(abs(state["samples"] - elapsed) <= 6, "samples follow the elapsed time", (state["samples"], round(elapsed)))
    image = picture(device, shots, "chart-mode-8s")
    check(near(image.polar(30, 150), DARK["pressure"]), "the pressure ring is filled behind the head", image.polar(30, 150))
    check(near(image.polar(30, 96), DARK["flow"]), "and the flow ring", image.polar(30, 96))
    check(near(image.polar(33, 218), DARK["text"]), "the rim is bright behind the head", image.polar(33, 218))
    check(near(image.polar(30.4, 218), DARK["background"]), "with a gap at 5 s", image.polar(30.4, 218))
    ghost = mix(DARK["pressure"], DARK["background"], 25)
    check(near(image.polar(70, 180), ghost), "the 9 bar plan is a dim track ahead of the head", image.polar(70, 180))
    check(near(image.polar(100, 160), ghost), "then the 6 bar plan", image.polar(100, 160))
    check(near(image.polar(100, 180), DARK["background"]), "which is lower", image.polar(100, 180))
    check(near(image.polar(100, 218), mix(DARK["text"], DARK["background"], 34)), "the rim is grey to the planned end",
          image.polar(100, 218))
    check(near(image.polar(200, 218), mix(DARK["text"], DARK["background"], 10)), "and faint past it",
          image.polar(200, 218))
    check(near(image.polar(200, 150), DARK["background"]), "nothing is planned there", image.polar(200, 150))
    # The generated chart's gauges fill the circle at radius 227, where the view has only its pips.
    check(ring(image, 227) < 10 and ring(image, 237) == 0, "the ring gauges are not drawn",
          (ring(image, 227), ring(image, 237)))

    section("The mode changes while the status screen is open")
    settings(device, statusDisplayMode=0)
    state = view(device)
    check(not state["shown"], "progress mode hides the view", state)
    check(not state["dialsHidden"] and not state["contentsHidden"], "and shows what it had hidden", state)
    image = picture(device, shots, "back-to-progress")
    check(near(image.at(*PAUSE_BAR), DARK["text"], 40), "the generated pause button is back", image.at(*PAUSE_BAR))
    check(ring(image, 215) > 100, "and the ring gauges", ring(image, 215))
    before = view(device)["samples"]
    wait(device, 2000)
    during = view(device)["samples"]
    check(during - before >= 6, "the shot is recorded while the view is hidden", (before, during))
    settings(device, statusDisplayMode=1)
    state = view(device)
    check(state["shown"] and state["dialsHidden"] and state["contentsHidden"], "chart mode shows the view again", state)
    elapsed = (time.time() - started) * 4
    check(abs(state["samples"] - elapsed) <= 6, "with no part of the shot missing", (state["samples"], round(elapsed)))

    section("The stop control")
    tap_control(device)
    check(wait_for(device, lambda: screen(device) == BREW, 5), "a tap on it stops the brew and returns to the brew screen")
    state = view(device)
    check(not state["shown"], "the view is not shown on the brew screen", state)
    check(not state["dialsHidden"] and not state["contentsHidden"], "and nothing is left hidden", state)


def themed(device, shots, name, degrees, theme):
    """A screenshot once the theme has been applied: an idle display renders only every 2.5 s."""
    for _ in range(10):
        image = picture(device, None, name)
        if near(image.polar(degrees, 150), theme["background"]):
            break
        wait(device, 400)
    return picture(device, shots, name)


def finished_shot(device, shots):
    section("A shot that ends by itself")
    check(start_brew(device), "a brew shows the status screen")
    wait(device, 4000)
    picture(device, shots, "shot-04s")
    wait(device, 6000)
    picture(device, shots, "shot-10s")
    wait(device, 6000)
    picture(device, shots, "shot-16s")
    check(wait_for(device, lambda: not view(device)["running"], 30), "the shot ends")
    wait(device, 600)
    state = view(device)
    check(screen(device) == STATUS and state["shown"], "the view stays", state)
    check(not state["stopIsPause"], "the control is the check", state)
    check(76 <= state["samples"] <= 92, "about 21 s were recorded: the first phase ended early", state["samples"])
    image = picture(device, shots, "shot-finished")
    head = state["samples"] * 1.5
    check(near(image.polar(head - 4, 218), DARK["text"]), "the rim is bright up to the head", image.polar(head - 4, 218))
    faint = mix(DARK["text"], DARK["background"], 10)
    check(near(image.polar(head + 4, 218), faint), "and faint past it: nothing planned is left", image.polar(head + 4, 218))
    check(near(image.polar(head + 4, 150), DARK["background"]), "no plan is left in the ring", image.polar(head + 4, 150))
    check(near(image.polar(60, 180), DARK["pressure"]), "what happened stays", image.polar(60, 180))

    section("The theme")
    settings(device, themeMode=1)
    image = themed(device, shots, "shot-finished-light", head + 20, LIGHT)
    check(near(image.polar(head + 20, 150), LIGHT["background"]), "the light theme repaints the background",
          image.polar(head + 20, 150))
    check(near(image.polar(60, 180), LIGHT["pressure"]), "the pressure ring", image.polar(60, 180))
    check(near(image.polar(60, 96), LIGHT["flow"]), "and the flow ring, in a green that shows on white", image.polar(60, 96))
    check(view(device)["shown"], "the view is still shown")
    settings(device, themeMode=0)
    image = themed(device, shots, "shot-finished-dark-again", head + 20, DARK)
    check(near(image.polar(head + 20, 150), DARK["background"]), "and the dark theme repaints it back",
          image.polar(head + 20, 150))

    tap_control(device)
    check(wait_for(device, lambda: screen(device) == BREW, 5), "a tap on the check returns to the brew screen")


def error_during_a_shot(device, shots):
    section("Error 4 during a shot")
    check(start_brew(device), "a brew shows the status screen")
    wait(device, 3000)
    check(view(device)["shown"], "the view is shown")
    device.console("controller error 4")
    check(wait_for(device, lambda: screen(device) == STANDBY, 5), "the standby screen replaces it")
    wait(device, 600)
    state = view(device)
    check(not state["shown"], "the view is not on the display", state)
    check(not state["dialsHidden"] and not state["contentsHidden"], "and nothing is left hidden", state)
    check(device.ui()["topLayer"] == 0, "nothing is on the top layer")
    image = picture(device, shots, "error-4")
    empty = all(near(image.polar(angle, radius), DARK["background"])
                for angle in (10, 20, 30) for radius in (96, 150, 180))
    check(empty, "none of the view's rings is drawn", [image.polar(angle, 150) for angle in (10, 20, 30)])


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--program", default=sim.ROOT / ".pio" / "build" / "display-sim" / "program", type=pathlib.Path)
    parser.add_argument("--port", default=8097, type=int)
    parser.add_argument("--shots", type=pathlib.Path, help="keep the screenshots here")
    args = parser.parse_args()
    if not args.program.exists():
        raise SystemExit(f"{args.program} not found: run `pio run -e display-sim` first")
    shots = args.shots.resolve() if args.shots else None
    if shots:
        shots.mkdir(parents=True, exist_ok=True)

    workdir = pathlib.Path(tempfile.mkdtemp(prefix="gm-shot-view-"))
    # A finished setup wizard, progress mode, and the pro profile selected.
    (workdir / "sim_data" / "nvs").mkdir(parents=True)
    (workdir / "sim_data" / "nvs" / "controller.json").write_text(
        json.dumps({"setup_ok": "1", "sdm": "0", "sp": PROFILE["id"], "fp": PROFILE["id"]}))
    (workdir / "sim_data" / "littlefs" / "p").mkdir(parents=True)
    (workdir / "sim_data" / "littlefs" / "p" / f"{PROFILE['id']}.json").write_text(json.dumps(PROFILE))
    device = sim.Device(args.program.resolve(), args.port, workdir)
    try:
        device.start()
        wait(device, 2500)  # the start screen's fade
        progress_mode(device, shots)
        chart_mode(device, shots)
        finished_shot(device, shots)
        error_during_a_shot(device, shots)
    finally:
        device.stop()
        shutil.rmtree(workdir, ignore_errors=True)

    print(f"\n{sim.checks - len(sim.failures)} of {sim.checks} checks passed")
    for failure in sim.failures:
        print("FAILED:", failure)
    return 1 if sim.failures else 0


if __name__ == "__main__":
    sys.exit(main())
