#!/usr/bin/env python3
"""End-to-end check of the mode swipe (openspec/specs/mode-swipe) against the desktop simulator.

Starts the simulator with a fresh data folder and its console (sim/README.md), drags a simulated finger across the
real screens and reads the mode and the screen back (`modes`). Checks the pages in both directions and that a swipe stops at each end with a grinder
configured, that no swipe reaches Grind once "Alt Relay / SSR2 Function" is None, that a swipe from the grind screen
then leads to brew, that a drag starting on the start button changes mode without starting anything, that a 70 px
swipe changes page wherever it begins (each button, the tick ring, the title, a page icon, bare screen) and presses
nothing, that a slow one and one with a rest on the way do too, that a short, a diagonal and a held drag change
nothing, what a flick that lifts as it moves does, that a swipe on standby does nothing (it is not a tap), that one does nothing on the menu, while water runs,
over the brew page's warning confirmation or flush caution and during a shot, that swipe up still opens the menu, and
that opening it keeps the mode unless something runs (openspec/specs/menu-open). After each drag it reads what the
display made of it (`touch`, the `Swipe` log line) and at the end that the log has one line for each.

    pio run -e display-sim
    scripts/mode_swipe_simtest.py [--port 8096] [--shots DIR]

Python standard library only. Takes about two minutes. Exits 0 when every check passes. The order itself is covered
case by case in test/test_mode_menu. The simulator's mock machine is single-boiler. Set SDL_VIDEODRIVER=dummy to run it without a window.
"""

import argparse
import json
import pathlib
import shutil
import sys
import tempfile

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import client_auth_simtest as sim  # noqa: E402  (the simulator and its console)

check, section = sim.check, sim.section

STANDBY, BREW, STATUS, MENU, STEAM, WATER, GRIND = 1, 2, 3, 4, 5, 6, 7  # SCREEN_ID_* in eez/screens.h
MODE_STANDBY, MODE_BREW, MODE_STEAM, MODE_WATER, MODE_GRIND = 0, 1, 2, 3, 4  # src/display/core/constants.h
NAMES = {BREW: "brew", STEAM: "steam", WATER: "water", GRIND: "grind"}
MODE_OF = {BREW: MODE_BREW, STEAM: MODE_STEAM, WATER: MODE_WATER, GRIND: MODE_GRIND}
LEFT, RIGHT, UP = "340 240 140 240", "140 240 340 240", "240 340 240 140"
MENU_LEFT, MENU_DOWN = "275 385 205 385", "240 350 240 410"  # between the icons: a drag from an icon taps it
WAKE, START = "240 390", "240 372"
START_ANYWAY = "335 372"  # on the brew page's warning confirmation
MENU_BREW, MENU_STEAM = "240 110", "355 300"  # the menu's icons with three shown
LEFT_FROM_START = "240 372 40 372"  # a swipe left that begins on the start button


def modes(device):
    return json.loads(device.console("modes"))


def swipe(device, stroke):
    device.console("swipe " + stroke)
    return modes(device)


def touch(device):
    """The last press that travelled beyond a tap, as the display's log line had it."""
    return json.loads(device.console("touch"))


def made(device, stroke, verdict, what):
    """Drags, and returns the modes and whether the display made `verdict` and `what` of this drag (and the report)."""
    before = touch(device)["count"]
    state = swipe(device, stroke)
    report = touch(device)
    return state, report["count"] == before + 1 and report["verdict"] == verdict and report["made"] == what, report


def walk(device, stroke, expected, what):
    """Swipes once for each screen in `expected` and checks the screen and the mode after each."""
    for screen in expected:
        state = swipe(device, stroke)
        check(state["screen"] == screen and state["mode"] == MODE_OF[screen],
              f"{what}: {NAMES[screen]}", json.dumps(state))


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--program", default=sim.ROOT / ".pio" / "build" / "display-sim" / "program",
                        type=pathlib.Path)
    parser.add_argument("--port", default=8096, type=int)
    parser.add_argument("--shots", type=pathlib.Path, help="save a screenshot of each screen the swipe reaches here")
    args = parser.parse_args()
    if not args.program.exists():
        raise SystemExit(f"{args.program} not found: run `pio run -e display-sim` first")
    shots = args.shots.resolve() if args.shots else None
    if shots:
        shots.mkdir(parents=True, exist_ok=True)

    def shot(name):
        if shots:
            device.console(f"shot {shots / name}.bmp")
            sim.to_png(shots / f"{name}.bmp")

    workdir = pathlib.Path(tempfile.mkdtemp(prefix="gm-mode-swipe-"))
    (workdir / "sim_data" / "nvs").mkdir(parents=True)
    (workdir / "sim_data" / "nvs" / "controller.json").write_text(json.dumps({"setup_ok": "1"}))  # no welcome screen
    device = sim.Device(args.program.resolve(), args.port, workdir)
    try:
        device.start()
        device.console("wait 3000")

        section("Standby")
        state = modes(device)
        check(state["screen"] == STANDBY and state["mode"] == MODE_STANDBY, "starts in standby", json.dumps(state))
        state, said, report = made(device, LEFT, "left", "not a mode page, left to LVGL")
        check(state["screen"] == STANDBY and state["mode"] == MODE_STANDBY and said,
              "a swipe left is not a tap and leaves standby alone", f"{state} {report}")
        device.console("tap " + WAKE)
        device.console("wait 1500")
        state = modes(device)
        check(state["screen"] == BREW and state["mode"] == MODE_BREW, "a tap wakes it into brew", json.dumps(state))

        section("Grinder configured (the default): grind, water, brew, steam")
        check(state["offered"] == [MODE_GRIND, MODE_WATER, MODE_BREW, MODE_STEAM], "the menu offers all four",
              json.dumps(state))
        shot("2-brew")
        walk(device, LEFT, [STEAM], "swipe left")
        shot("3-steam")
        state, said, report = made(device, LEFT, "left", "no page further")
        check(state["screen"] == STEAM and state["mode"] == MODE_STEAM and said,
              "at the right-hand end, swipe left stays on: steam", f"{state} {report}")
        walk(device, RIGHT, [BREW, WATER], "swipe right")
        shot("1-water")
        walk(device, RIGHT, [GRIND], "swipe right")
        shot("0-grind")
        walk(device, RIGHT, [GRIND], "at the left-hand end, swipe right stays on")
        walk(device, LEFT, [WATER, BREW, STEAM], "swipe left")
        walk(device, RIGHT, [BREW, WATER, GRIND], "swipe right")

        section("No grinder (Alt Relay / SSR2 Function: None): water, brew, steam")
        device.console("altrelay 0")
        device.console("wait 3000")  # the display reads its settings when it redraws, every 2.5 s when idle
        state = modes(device)
        check(state["offered"] == [MODE_WATER, MODE_BREW, MODE_STEAM], "the menu no longer offers grind",
              json.dumps(state))
        walk(device, RIGHT, [BREW], "from the grind screen, swipe right")
        walk(device, RIGHT, [WATER], "swipe right")
        walk(device, RIGHT, [WATER], "at the left-hand end, swipe right stays on")
        walk(device, LEFT, [BREW, STEAM, STEAM], "swipe left")
        walk(device, RIGHT, [BREW, WATER], "swipe right")

        section("A drag that starts on the start button")
        state = swipe(device, LEFT_FROM_START)
        check(state["screen"] == BREW and not state["active"], "changes mode and starts nothing", json.dumps(state))

        section("Wherever the finger lands: 70 px left in a fifth of a second")
        home = json.loads(device.console("home"))
        icon = home["pageIconAt"][home["pageIcons"].index(MODE_STEAM)]
        starts = [("the standby button", home["standby"]["x"], home["standby"]["y"]),
                  ("the profile button", home["profile"]["x"], home["profile"]["y"]),
                  ("the adjust button", home["adjust"]["x"], home["adjust"]["y"]),
                  ("the start button", 240, 372),
                  ("the tick ring", 446, 280),
                  ("the page's title", 240, 100),
                  ("a page icon", icon[0], icon[1]),
                  ("the menu hint at the bottom", 240, 455),
                  ("the temperature", 240, 240),
                  ("the readouts at the top", 240, 40)]
        for name, x, y in starts:
            device.console("wait 800")  # so that a tap on what is under the finger would count
            state, said, report = made(device, f"{x} {y} {x - 70} {y}", "left", "steam page shown")
            ui = device.ui()
            check(state["screen"] == STEAM and state["mode"] == MODE_STEAM and not state["active"] and said
                  and ui["flushPrompt"] == 0, f"from {name}: the steam page, and nothing else", f"{state} {report}")
            device.console("wait 800")
            state, said, report = made(device, f"{x - 70} {y} {x} {y}", "right", "brew page shown")
            check(state["screen"] == BREW and state["mode"] == MODE_BREW and not state["active"] and said,
                  f"and back to {name}: the brew page", f"{state} {report}")

        section("However slowly")
        for stroke, name in (("340 200 220 200 1500", "120 px in 1.5 s"), ("340 200 220 200 3000", "120 px in 3 s"),
                             ("340 200 260 200 200 300", "40 px, a rest of 0.3 s, 40 px further"),
                             ("240 372 120 372 1500", "120 px in 1.5 s beginning on start"),
                             ("240 372 120 372 3000", "120 px in 3 s beginning on start")):
            device.console("wait 800")
            state, said, report = made(device, stroke, "left", "steam page shown")
            ui = device.ui()
            check(state["screen"] == STEAM and not state["active"] and said and ui["flushPrompt"] == 0,
                  f"{name}: the steam page", f"{state} {report} {ui}")
            walk(device, RIGHT, [BREW], "and back")

        section("A flick: the finger lifts on its last move, and no read need see it there")
        flick = "{} 200 {} 200 {} 0 0 0"  # swipe X1 Y1 X2 Y2 MS, no pause, no rest where it landed or where it ends
        for _ in range(4):
            device.console("wait 800")
            state = swipe(device, flick.format(340, 240, 200))
            check(state["screen"] == STEAM and not state["active"], "100 px in 0.2 s: the steam page",
                  f"{state} {touch(device)}")
            walk(device, RIGHT, [BREW], "and back")
        for _ in range(4):
            device.console("wait 800")
            state = swipe(device, flick.format(340, 300, 100))
            check(state["screen"] == BREW and not state["active"], "40 px in 0.1 s changes nothing",
                  f"{state} {touch(device)}")
        # What depends on when the reads fall is reported, not checked: a 70 px flick is judged at the lift, from
        # where the finger was heading (swipe::carried), unless its last sample was already 60 px out.
        # What the report says of each is checked: the numbers a judgement at the lift was made from give a point 60 px
        # out, and a line written while the finger was down has no time to a lift.
        shown, at_lift, explained = 0, 0, True
        for _ in range(6):
            device.console("wait 800")
            state = swipe(device, flick.format(340, 270, 140))
            report = touch(device)
            if report["atLift"]:
                carried = report["stepDx"] * min(report["upMs"], report["stepMs"]) // max(report["stepMs"], 1)
                explained = explained and report["upMs"] >= 0 and abs(report["dx"] + carried) >= 59
            else:
                explained = explained and (report["upMs"] == -1) == (state["screen"] == STEAM)
            explained = explained and report["sinceLiftMs"] > 500
            if state["screen"] == STEAM:
                shown += 1
                at_lift += report["atLift"]
                swipe(device, RIGHT)
        print(f"note 70 px in 0.14 s: the steam page {shown} times of 6, {at_lift} of them judged at the lift")
        check(explained, "each report gives the last step and the time to the lift its verdict was made from",
              str(touch(device)))
        check(modes(device)["screen"] == BREW, "the brew page is shown again")

        section("No swipe")
        device.console("wait 800")
        for stroke, name, verdict, what in (
                ("340 200 300 200", "40 px left", "none", "short, no swipe"),
                ("340 200 270 250", "70 px left and 50 px down", "diagonal", "left to LVGL"),
                ("340 200 220 200 200 0 600", "a finger that rests 0.6 s before it goes", "none", "held first, no swipe"),
                ("240 240 240 320", "80 px down", "down", "left to LVGL")):
            state, said, report = made(device, stroke, verdict, what)
            check(state["screen"] == BREW and state["mode"] == MODE_BREW and not state["active"] and said,
                  f"{name} changes nothing", f"{state} {report}")
        state, said, report = made(device, "240 372 120 372 200 0 700", "none", "held first, no swipe")
        ui = device.ui()
        check(state["screen"] == BREW and ui["flushPrompt"] == 1 and said,
              "a hold on start that then slides away opens the flush caution and changes no page", f"{state} {report} {ui}")
        state, said, report = made(device, LEFT, "left", "ignored, the page asks a question")
        ui = device.ui()
        check(state["screen"] == BREW and state["mode"] == MODE_BREW and ui["flushPrompt"] == 1 and said,
              "a swipe left leaves the flush caution alone", f"{state} {report} {ui}")
        device.console("tap 165 370")  # the caution's back (flushPrompt in scripts/eez/fork_edits.py)
        device.console("wait 800")
        check(device.ui()["flushPrompt"] == 0, "its back closes it")

        section("Swipe up and the menu")
        state, said, report = made(device, UP, "up", "left to LVGL")
        check(state["screen"] == MENU and said, "swipe up opens the menu", f"{state} {report}")
        shot("4-menu-without-grind")
        state, said, report = made(device, MENU_LEFT, "left", "not a mode page, left to LVGL")
        check(state["screen"] == MENU and state["mode"] == MODE_BREW and said, "a swipe left leaves the menu alone",
              f"{state} {report}")
        state = swipe(device, MENU_DOWN)
        check(state["screen"] == MENU, "a swipe down leaves the menu alone", json.dumps(state))

        section("Opening the menu keeps the mode (openspec/specs/menu-open)")
        device.console("tap " + MENU_BREW)
        device.console("wait 500")
        walk(device, LEFT, [STEAM], "swipe left")
        state = swipe(device, UP)
        check(state["screen"] == MENU and state["mode"] == MODE_STEAM, "from the steam page the machine stays in steam",
              json.dumps(state))
        device.console("tap " + MENU_STEAM)
        device.console("wait 500")
        state = modes(device)
        check(state["screen"] == STEAM and state["mode"] == MODE_STEAM and not state["active"],
              "Steam from there shows the steam page and starts nothing", json.dumps(state))
        swipe(device, UP)
        device.console("tap " + MENU_BREW)
        device.console("wait 500")
        state = modes(device)
        check(state["screen"] == BREW and state["mode"] == MODE_BREW, "Brew from there sets brew mode",
              json.dumps(state))
        walk(device, RIGHT, [WATER], "swipe right")
        device.console("wait 800")  # a start control ignores taps for 0.7 s after its page appears
        device.console("tap " + START)
        device.console("wait 500")
        check(modes(device)["active"], "water runs")
        state = swipe(device, UP)
        check(state["screen"] == MENU and state["mode"] == MODE_BREW and not state["active"],
              "with water running, the menu still stops it and sets brew mode", json.dumps(state))

        section("While something runs")
        device.console("altrelay 1")
        device.console("wait 3000")
        device.console("screen standby")  # the console's way off the menu; the mode stays brew
        device.console("wait 1000")
        device.console("tap " + WAKE)
        device.console("wait 1500")
        walk(device, RIGHT, [WATER], "swipe right")
        device.console("wait 800")  # a start control ignores taps for 0.7 s after its page appears
        device.console("tap " + START)
        device.console("wait 500")
        state = modes(device)
        check(state["active"] and state["screen"] == WATER, "water runs", json.dumps(state))
        for stroke, name in ((LEFT, "left"), (RIGHT, "right")):
            state, said, report = made(device, stroke, name, "ignored, something runs")
            check(state["active"] and state["screen"] == WATER and state["mode"] == MODE_WATER and said,
                  f"a swipe {name} leaves the running water alone", f"{state} {report}")
        state, said, report = made(device, "240 372 170 372", "left", "ignored, something runs")
        check(state["active"] and state["screen"] == WATER and said,
              "a swipe left that begins on the stop control does not stop it either", f"{state} {report}")
        device.console("tap " + START)
        device.console("wait 500")
        state = modes(device)
        check(not state["active"] and state["screen"] == WATER, "a tap stops it", json.dumps(state))
        walk(device, LEFT, [BREW], "swipe left again")
        # The machine has been in steam mode, so the start asks first ("Close the steam valve", spec steam-valve-reminder).
        device.console("wait 800")
        device.console("tap " + START)
        device.console("wait 1000")
        state = modes(device)
        check(not state["active"] and state["screen"] == BREW, "start asks for confirmation of a warning",
              json.dumps(state))
        for stroke, name in ((LEFT, "left"), (RIGHT, "right")):
            state, said, report = made(device, stroke, name, "ignored, the page asks a question")
            check(state["screen"] == BREW and state["mode"] == MODE_BREW and not state["active"] and said,
                  f"a swipe {name} leaves the confirmation alone", f"{state} {report}")
        device.console("tap " + START_ANYWAY)  # more than 0.7 s after the confirmation appeared
        device.console("wait 2000")
        state = modes(device)
        check(state["active"] and state["screen"] == STATUS, "a shot runs on the status screen", json.dumps(state))
        state, said, report = made(device, LEFT, "left", "not a mode page, left to LVGL")
        check(state["active"] and state["screen"] == STATUS and state["mode"] == MODE_BREW and said,
              "a swipe left leaves the shot alone", f"{state} {report}")

        section("The log")
        lines = [line for line in device.log().splitlines() if "samples, longest gap" in line]
        drags = touch(device)["count"]
        check(len(lines) == drags and drags > 40, f"one line for each of the {drags} drags", f"{len(lines)} lines")
        for text in ("left: steam page shown (dx -", "right: brew page shown (dx ", "left: no page further (dx -",
                     "left: ignored, something runs", "right: ignored, the page asks a question",
                     "none: short, no swipe (dx -40, dy 0, ", "none: held first, no swipe", "diagonal: left to LVGL",
                     "up: left to LVGL", "left: not a mode page, left to LVGL"):
            check(any(text in line for line in lines), f"a line says \"{text.split(' (')[0]}\"")
        check(all(", last step " in line for line in lines), "every line gives the last step")
        judged = [line for line in lines if "judged at the lift" in line]
        check(all(" ms later, judged at the lift" in line for line in judged),
              f"the {len(judged)} lines judged at the lift say how long after the last sample that was")
        check(sum(" ms after the last lift)" in line for line in lines) >= len(lines) - 1,
              "every line, but the first press's, says how long after the last lift the press landed")
    finally:
        device.stop()
        shutil.rmtree(workdir, ignore_errors=True)

    print(f"\n{sim.checks - len(sim.failures)} of {sim.checks} checks passed")
    for failure in sim.failures:
        print("FAILED:", failure)
    return 1 if sim.failures else 0


if __name__ == "__main__":
    sys.exit(main())
