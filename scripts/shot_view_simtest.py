#!/usr/bin/env python3
"""End-to-end check of the shot view (the dial and the glance view) against the desktop simulator.

Starts the simulator with a fresh data folder, a pro profile and its console (sim/README.md), pulls simulated shots
through the real tap path and reads the view's state (`shotview`) and the pixels of screenshots. Checks that progress
mode is as upstream draws it, that a brew the view did not see start is left to the generated screen, that the dial
shows with the ring gauges and the generated contents hidden, that the setting can change while the status screen is
open with no part of the shot lost, that a swipe left or right changes the view (one that starts on the stop control
too, without stopping the shot) and a new brew opens on the setting's view again, that the stop control stops a shot
and its check leaves a finished one, that a finished shot says how it ended, that a scale's weight fills the centre
and ends the shot on its target, that the light theme repaints the picture, and that error 4 during a shot puts the
standby screen up with nothing of the view on it. The spec is openspec/specs/shot-view.

    pio run -e display-sim
    scripts/shot_view_simtest.py [--port 8097] [--shots DIR]

Python standard library only. Takes about three minutes. Exits 0 when every check passes. The picture's rules (the
bands, the value scale, the plan's re-anchoring, the temperature colour) are covered pixel by pixel in
test/test_radial_shot, not here. Set SDL_VIDEODRIVER=dummy to run it without a window.
"""

import argparse
import json
import math
import pathlib
import re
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
PROGRESS, DIAL, GLANCE = 0, 1, 2  # the status display mode: STATUS_DISPLAY_* in src/display/core/Settings.h
SPAN = 34000  # the profile's time, which is the ring's span
CENTRE_LEFT = (150, 240)  # a pixel of the dial's centre that no number covers

INSTANT = {"type": "instant", "target": "time", "duration": 0, "adaptive": False}
WEIGHT = [{"type": "volumetric", "operator": "gte", "value": 36}]
# Pre-infusion by flow that ends early on pressure, then 9 bar, then 6 bar: 34 s planned, about 29 s run. With a scale
# the shot ends at 36 g.
PROFILE = {
    "id": "radial", "label": "Radial", "type": "pro", "description": "", "temperature": 93, "dose": 18,
    "favorite": True, "selected": True, "utility": False,
    "phases": [
        {"name": "Preinfusion", "phase": "preinfusion", "valve": 1, "duration": 6, "temperature": 0,
         "transition": INSTANT, "pump": {"target": "flow", "pressure": 0, "flow": 2},
         "targets": [{"type": "pressure", "operator": "gte", "value": 7.5}]},
        {"name": "Brew", "phase": "brew", "valve": 1, "duration": 20, "temperature": 0,
         "transition": INSTANT, "pump": {"target": "pressure", "pressure": 9, "flow": 0}, "targets": WEIGHT},
        {"name": "Decline", "phase": "brew", "valve": 1, "duration": 8, "temperature": 0,
         "transition": INSTANT, "pump": {"target": "pressure", "pressure": 6, "flow": 0}, "targets": WEIGHT},
    ],
}

DARK = {"background": 0x131313, "text": 0xFAFAFA, "pressure": 0x2CA4F6, "flow": 0x1FFBA3, "coffee": 0x4A2E16}
LIGHT = {"background": 0xFAFAFA, "text": 0x131313, "pressure": 0x2A92F6, "flow": 0x0A8F5E, "coffee": 0xE3CDAF}
# How much of the text colour each part of the time band has, over the background (RadialShotPaint.h).
DONE, DONE_ODD, PLANNED, PLANNED_ODD, CAPPED_ODD, BEYOND, DOT_OFF = 100, 84, 50, 40, 22, 16, 30
PRESSURE_FILL, FLOW_FILL = 50, 42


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

    def ring(self, ms, radius):
        """The pixel `radius` from the centre where the ring shows `ms` of the shot: 300 degrees from 7 o'clock."""
        angle = math.radians(210 + 300 * ms / SPAN)
        return self.at(int(math.floor(239.5 + radius * math.sin(angle) + 0.5)),
                       int(math.floor(239.5 - radius * math.cos(angle) + 0.5)))


def near(pixel, colour, tolerance=10):
    """RGB565 loses the low bits, so a colour comes back a little off."""
    want = colour if isinstance(colour, tuple) else rgb(colour)
    return all(abs(a - b) <= tolerance for a, b in zip(pixel, want))


def slot_ms(slot):
    """The middle of one of the ring's 400 slots, as a time of the shot."""
    return (slot + 0.5) * SPAN / 400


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
    device.console("wait 800")  # start ignores taps for 0.7 s after the brew page appears (spec touch-guards)
    device.console("tap " + PLAY)
    return wait_for(device, lambda: screen(device) == STATUS, 5)


def tap_control(device):
    state = view(device)
    device.console(f"tap {state['controlX']} {state['controlY']}")


def swipe(device, x1, y1, x2, y2):
    device.console(f"swipe {x1} {y1} {x2} {y2}")
    wait(device, 500)


def progress_mode(device, shots):
    section("Progress mode is as upstream draws it")
    check(start_brew(device), "a brew shows the status screen")
    wait(device, 2500)
    state = view(device)
    check(not state["built"] and not state["shown"], "the view is neither built nor shown", state)
    image = picture(device, shots, "progress-mode")
    check(near(image.at(*PAUSE_BAR), DARK["text"], 40), "the generated pause button is drawn", image.at(*PAUSE_BAR))
    check(near(image.ring(6000, 190), DARK["background"]), "no band is drawn", image.ring(6000, 190))
    swipe(device, 340, 240, 140, 240)
    state = view(device)
    check(not state["built"] and screen(device) == STATUS, "a swipe to the side does nothing", state)

    section("A brew the view did not see start is left to the generated screen")
    wait(device, 1000)  # more than 3 s into the brew
    settings(device, statusDisplayMode=DIAL)
    state = view(device)
    check(state["built"] and not state["shown"], "with the dial chosen the view is built and not shown", state)
    check(not state["dialsHidden"] and not state["contentsHidden"], "and hides nothing", state)
    image = picture(device, shots, "late-dial-mode")
    check(near(image.ring(3000, 190), DARK["background"]), "none of its bands is drawn", image.ring(3000, 190))
    settings(device, statusDisplayMode=PROGRESS)
    device.console("tap " + GENERATED_PAUSE)
    check(wait_for(device, lambda: screen(device) == BREW, 5), "the generated pause button stops the brew")


def the_dial(device, shots):
    section("The dial")
    check(settings(device, statusDisplayMode=DIAL) == 200, "the status display is set to the dial")
    check(start_brew(device), "a brew shows the status screen")
    started = time.time()
    wait(device, 2000)
    state = view(device)
    check(state["built"] and state["shown"] and not state["glance"], "the dial is built and shown", state)
    check(state["dialsHidden"] and state["contentsHidden"], "the ring gauges and the generated contents are hidden", state)
    check(state["running"] and not state["checkShown"], "the shot runs and the control is the stop square", state)
    check(state["spanMs"] == SPAN, "the ring spans the profile's 34 s", state["spanMs"])
    check(state["top"] == 12 and state["scaleTop"] == "12", "a 9 bar plan is on the scale to 12", state)
    check(abs(state["controlX"] - 240) <= 1 and abs(state["controlY"] - 412) <= 1, "the stop control is at the bottom", state)
    check(not state["cup"], "with no scale the centre is not a cup", state)
    check(device.ui()["topLayer"] == 0, "nothing is on the top layer")

    wait(device, 5500)
    state = view(device)
    elapsed = (time.time() - started) * 4
    check(abs(state["samples"] - elapsed) <= 6, "samples follow the elapsed time", (state["samples"], round(elapsed)))
    check(state["heroUnit"] == "s" and state["sub"] == "of 34 s", "the centre counts the seconds of 34", state)
    check(abs(int(state["hero"]) - state["elapsedMs"] // 1000) <= 1, "as whole seconds", (state["hero"], state["elapsedMs"]))
    check([c[1] for c in state["columns"]] == ["of 9 bar", "ml/s"], "with the pressure of 9 bar and the flow",
          state["columns"])
    check(abs(float(state["columns"][0][0]) - 9.0) <= 0.2, "the pressure is the controller's", state["columns"])
    check(state["temperature"].isdigit() and state["temperatureUnit"] == "\u00b0C", "and the boiler's temperature", state)
    check(state["note"] == "", "no note is shown", state["note"])

    image = picture(device, shots, "dial-08s")
    background, text = DARK["background"], DARK["text"]
    check(near(image.ring(500, 232), mix(text, background, DONE)), "the time band is bright behind the hand",
          image.ring(500, 232))
    check(near(image.ring(5000, 232), mix(text, background, DONE_ODD)), "a shade darker in the second phase",
          image.ring(5000, 232))
    check(near(image.ring(15000, 232), mix(text, background, PLANNED_ODD)), "grey where that phase is still to come",
          image.ring(15000, 232))
    check(near(image.ring(25000, 232), mix(text, background, PLANNED)), "and in the third phase", image.ring(25000, 232))
    check(near(image.ring(32500, 232), mix(text, background, BEYOND)), "and faint past the shot's expected end",
          image.ring(32500, 232))
    check(near(image.ring(10000, 232), background), "with a gap at 10 s", image.ring(10000, 232))
    check(near(image.ring(5000, 204.5), DARK["pressure"]), "the pressure band's edge is at 9 of 12 bar",
          image.ring(5000, 204.5))
    check(near(image.ring(5000, 185), mix(DARK["pressure"], background, PRESSURE_FILL)), "over its fill",
          image.ring(5000, 185))
    check(near(image.ring(5000, 212), background), "and nothing above it", image.ring(5000, 212))
    check(near(image.ring(5000, 117.7), DARK["flow"]), "the flow band's edge is at 1.3 ml/s", image.ring(5000, 117.7))
    check(near(image.ring(5000, 130), background), "and nothing above it", image.ring(5000, 130))
    check(not near(image.ring(slot_ms(180), 206), background), "the 9 bar plan is dashes ahead of the hand",
          image.ring(slot_ms(180), 206))
    check(near(image.ring(slot_ms(183), 206), background), "with gaps between them", image.ring(slot_ms(183), 206))
    check(near(image.ring(slot_ms(300), 194), image.ring(slot_ms(180), 206)), "then the 6 bar plan, lower",
          image.ring(slot_ms(300), 194))
    check(near(image.at(*CENTRE_LEFT), background), "the centre is empty around the numbers", image.at(*CENTRE_LEFT))
    check(near(image.at(239, 411), text), "the stop control has its square", image.at(239, 411))
    check(near(image.at(232, 462), text) and near(image.at(246, 462), mix(text, background, DOT_OFF)),
          "the first of two dots is lit", (image.at(232, 462), image.at(246, 462)))

    section("The setting changes while the status screen is open")
    settings(device, statusDisplayMode=PROGRESS)
    state = view(device)
    check(not state["shown"], "progress hides the view", state)
    check(not state["dialsHidden"] and not state["contentsHidden"], "and shows what it had hidden", state)
    image = picture(device, shots, "back-to-progress")
    check(near(image.at(*PAUSE_BAR), DARK["text"], 40), "the generated pause button is back", image.at(*PAUSE_BAR))
    before = view(device)["samples"]
    wait(device, 2000)
    during = view(device)["samples"]
    check(during - before >= 6, "the shot is recorded while the view is hidden", (before, during))
    settings(device, statusDisplayMode=GLANCE)
    state = view(device)
    check(state["shown"] and state["glance"], "the glance setting shows the glance view", state)
    check(state["dialsHidden"] and state["contentsHidden"], "with the generated parts hidden again", state)
    settings(device, statusDisplayMode=DIAL)
    state = view(device)
    check(state["shown"] and not state["glance"], "and the dial setting the dial", state)
    elapsed = (time.time() - started) * 4
    check(abs(state["samples"] - elapsed) <= 6, "with no part of the shot missing", (state["samples"], round(elapsed)))

    section("A swipe changes the view")
    swipe(device, 340, 240, 140, 240)
    state = view(device)
    check(state["shown"] and state["glance"] and state["running"], "a swipe left shows the glance view", state)
    check(screen(device) == STATUS, "on the status screen")
    image = picture(device, shots, "glance-swiped")
    check(near(image.ring(5000, 216), mix(text, background, DONE_ODD)), "its time band is wider", image.ring(5000, 216))
    check(near(image.ring(5000, 190), background) and near(image.ring(5000, 165), background), "and it has no bands",
          (image.ring(5000, 190), image.ring(5000, 165)))
    check(near(image.at(246, 462), text) and near(image.at(232, 462), mix(text, background, DOT_OFF)),
          "the second dot is lit", (image.at(232, 462), image.at(246, 462)))
    check(near(image.at(239, 411), text), "the stop control is the same", image.at(239, 411))
    check(state["sub"] == "of 34 s" and len(state["columns"]) == 2, "it shows the same numbers", state)
    swipe(device, 140, 240, 340, 240)
    state = view(device)
    check(state["shown"] and not state["glance"], "a swipe right shows the dial again", state)
    swipe(device, state["controlX"], state["controlY"], state["controlX"] - 200, state["controlY"])
    state = view(device)
    check(state["glance"], "a swipe that starts on the stop control changes the view", state)
    check(state["running"] and screen(device) == STATUS, "and does not stop the shot", state)
    settings(device, statusDisplayMode=DIAL)
    check(view(device)["glance"], "the swiped view stays for this brew whatever is saved")

    section("The stop control")
    tap_control(device)
    check(wait_for(device, lambda: screen(device) == BREW, 5), "a tap on it stops the brew and returns to the brew screen")
    state = view(device)
    check(not state["shown"], "the view is not shown on the brew screen", state)
    check(not state["dialsHidden"] and not state["contentsHidden"], "and nothing is left hidden", state)


def themed(device, shots, name, theme):
    """A screenshot once the theme has been applied: an idle display renders only every 2.5 s."""
    for _ in range(10):
        image = picture(device, None, name)
        if near(image.at(*CENTRE_LEFT), theme["background"]):
            break
        wait(device, 400)
    return picture(device, shots, name)


def finished_shot(device, shots):
    section("A shot that ends by itself")
    check(start_brew(device), "a brew shows the status screen")
    wait(device, 1500)
    state = view(device)
    check(state["shown"] and not state["glance"], "a new brew opens on the setting's view, not the swiped one", state)
    wait(device, 14000)
    picture(device, shots, "shot-16s")
    check(wait_for(device, lambda: not view(device)["running"], 30), "the shot ends")
    wait(device, 600)
    state = view(device)
    check(screen(device) == STATUS and state["shown"], "the view stays", state)
    check(state["checkShown"], "the control is the check", state)
    check(112 <= state["samples"] <= 124, "about 29 s were recorded: the first phase ended early", state["samples"])
    check(state["spanMs"] == SPAN, "the ring keeps its span", state["spanMs"])
    check(state["note"] == "Finished", "it says the shot finished", state["note"])
    seconds = float(state["hero"])
    check(abs(seconds - state["elapsedMs"] / 1000) < 0.06 and "." in state["hero"], "after how long, to a tenth",
          (state["hero"], state["elapsedMs"]))
    check([c[1] for c in state["columns"]] == ["peak bar", "avg ml/s"], "with the peak pressure and the average flow",
          state["columns"])
    check(abs(float(state["columns"][0][0]) - 9.0) <= 0.2, "the peak was 9 bar", state["columns"])
    check(state["temperatureUnit"] in ("\u00b0C lowest", "\u00b0C highest"), "and the boiler's worst temperature",
          state["temperatureUnit"])
    image = picture(device, shots, "shot-finished")
    end = state["elapsedMs"]
    background, text = DARK["background"], DARK["text"]
    check(near(image.ring(end - 1500, 232), text), "the time band is bright up to the end: the third phase",
          image.ring(end - 1500, 232))
    check(near(image.ring(end + 1500, 232), mix(text, background, BEYOND)), "and faint past it: nothing planned is left",
          image.ring(end + 1500, 232))
    check(near(image.ring(end + 1500, 200), background) and near(image.ring(end + 1500, 209), background),
          "no plan is left in the pressure band", (image.ring(end + 1500, 200), image.ring(end + 1500, 209)))
    check(near(image.ring(15000, 204.5), DARK["pressure"]), "what happened stays", image.ring(15000, 204.5))
    check(near(image.ring(end - 1500, 192.5), DARK["pressure"]), "the decline to 6 bar too", image.ring(end - 1500, 192.5))

    section("The theme")
    settings(device, themeMode=1)
    image = themed(device, shots, "shot-finished-light", LIGHT)
    check(near(image.at(*CENTRE_LEFT), LIGHT["background"]), "the light theme repaints the background",
          image.at(*CENTRE_LEFT))
    check(near(image.ring(15000, 204.5), LIGHT["pressure"]), "the pressure band", image.ring(15000, 204.5))
    check(near(image.ring(15000, 117.7), LIGHT["flow"]), "and the flow band, in a green that shows on white",
          image.ring(15000, 117.7))
    check(near(image.ring(500, 232), LIGHT["text"]), "the time band is dark on light", image.ring(500, 232))
    check(view(device)["shown"], "the view is still shown")
    settings(device, themeMode=0)
    image = themed(device, shots, "shot-finished-dark-again", DARK)
    check(near(image.at(*CENTRE_LEFT), DARK["background"]), "and the dark theme repaints it back", image.at(*CENTRE_LEFT))

    tap_control(device)
    check(wait_for(device, lambda: screen(device) == BREW, 5), "a tap on the check returns to the brew screen")


def with_a_scale(device, shots):
    section("A scale's weight, on the glance setting")
    settings(device, statusDisplayMode=GLANCE)
    device.console("scale 0")
    wait(device, 2500)  # the scale connects
    check(start_brew(device), "a brew shows the status screen")
    wait(device, 2000)
    state = view(device)
    check(state["shown"] and state["glance"], "the brew opens on the glance view", state)
    check(state["cup"] and state["fillRow"] == 480, "the face is an empty cup", state)
    check(state["heroUnit"] == "g" and state["sub"] == "of 36 g", "the large number is the weight of 36 g", state)
    check([c[1] for c in state["columns"]] == ["of 34 s", "of 9 bar", "ml/s"], "with the time in the row below",
          state["columns"])
    device.console("scale 12")
    wait(device, 1500)
    state = view(device)
    check(state["hero"] == "12.0", "the weight is the scale's", state["hero"])
    check(300 <= state["fillRow"] <= 316, "and a third of the face is filled", state["fillRow"])
    image = picture(device, shots, "glance-scale-12g")
    check(near(image.at(100, 380), DARK["coffee"]), "in the colour of coffee", image.at(100, 380))
    check(near(image.at(100, 200), DARK["background"]), "up to the weight's level", image.at(100, 200))
    check(near(image.ring(15000, 226), mix(DARK["text"], DARK["background"], CAPPED_ODD)),
          "the time still allowed is dimmer: the weight will end the shot", image.ring(15000, 226))
    swipe(device, 140, 240, 340, 240)
    state = view(device)
    check(not state["glance"] and state["cup"], "on the dial the cup is the centre", state)
    check(250 <= state["fillRow"] <= 290, "a third full", state["fillRow"])
    image = picture(device, shots, "dial-scale-12g")
    check(near(image.at(240, 345), DARK["coffee"]), "filled from the bottom", image.at(240, 345))
    check(near(image.at(*CENTRE_LEFT), DARK["background"]), "and empty above", image.at(*CENTRE_LEFT))
    check(state["heroUnit"] == "g" and len(state["columns"]) == 3, "with the same numbers", state)
    device.console("scale 37")
    check(wait_for(device, lambda: not view(device)["running"], 10), "the shot ends when the weight is reached")
    wait(device, 600)
    state = view(device)
    check(state["note"] == "Target reached", "and says so", state["note"])
    check(36 <= float(state["hero"]) <= 37.1 and state["fillRow"] == 129, "the cup is full",
          (state["hero"], state["fillRow"]))
    check(re.fullmatch(r"in \d+\.\d s \u2022 1 : 2\.[01]", state["sub"]) is not None,
          "with the time and the ratio to the 18 g dose", state["sub"])
    check(len(state["columns"]) == 2, "and the peak and the average below", state["columns"])
    check(state["spanMs"] == SPAN, "the ring keeps its span", state["spanMs"])
    picture(device, shots, "dial-scale-finished")
    tap_control(device)
    check(wait_for(device, lambda: screen(device) == BREW, 5), "a tap on the check returns to the brew screen")
    device.console("scale off")
    wait(device, 2500)


def error_during_a_shot(device, shots):
    section("Error 4 during a shot")
    check(start_brew(device), "a brew shows the status screen")
    wait(device, 3000)
    state = view(device)
    check(state["shown"] and state["glance"] and not state["cup"], "the glance view is shown, with no cup", state)
    device.console("controller error 4")
    check(wait_for(device, lambda: screen(device) == STANDBY, 5), "the standby screen replaces it")
    wait(device, 600)
    state = view(device)
    check(not state["shown"], "the view is not on the display", state)
    check(not state["dialsHidden"] and not state["contentsHidden"], "and nothing is left hidden", state)
    # Error 4 is the thermal error: the boiler fault panel (openspec/specs/uncommanded-heat) is on the top layer.
    check(device.ui()["topLayer"] == 1, "only the boiler fault panel is on the top layer", device.ui())
    image = picture(device, shots, "error-4")
    empty = all(near(image.ring(ms, radius), DARK["background"]) for ms in (500, 1500, 20000) for radius in (220, 232))
    check(empty, "nothing of the view's time band is drawn", [image.ring(ms, 232) for ms in (500, 1500, 20000)])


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

    device = sim.Device(args.program, args.port, workdir)
    device.start()
    try:
        wait(device, 2500)
        progress_mode(device, shots)
        the_dial(device, shots)
        finished_shot(device, shots)
        with_a_scale(device, shots)
        error_during_a_shot(device, shots)
    finally:
        device.stop()

    print(f"\n{sim.checks - len(sim.failures)} of {sim.checks} checks passed")
    if sim.failures:
        print("failed:\n  " + "\n  ".join(sim.failures))
        print(f"the simulator's data and log are in {workdir}")
        return 1
    shutil.rmtree(workdir, ignore_errors=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())
