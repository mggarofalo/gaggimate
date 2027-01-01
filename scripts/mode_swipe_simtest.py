#!/usr/bin/env python3
"""End-to-end check of the mode swipe (openspec/specs/mode-swipe) against the desktop simulator.

Starts the simulator with a fresh data folder and its console (sim/README.md), drags a simulated finger across the
real screens and reads the mode and the screen back (`modes`). Checks the pages in both directions and that a swipe stops at each end with a grinder
configured, that no swipe reaches Grind once "Alt Relay / SSR2 Function" is None, that a swipe from the grind screen
then leads to brew, that a drag starting on the start button changes mode without starting anything, that a swipe
on standby does nothing (it is not a tap), that one does nothing on the menu, while water runs, over the brew page's
warning confirmation and during a shot, that swipe up still opens the menu, and that opening it keeps the
mode unless something runs (openspec/specs/menu-open).

    pio run -e display-sim
    scripts/mode_swipe_simtest.py [--port 8096] [--shots DIR]

Python standard library only. Takes about a minute. Exits 0 when every check passes. The order itself is covered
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
        state = swipe(device, LEFT)
        check(state["screen"] == STANDBY and state["mode"] == MODE_STANDBY,
              "a swipe left is not a tap and leaves standby alone", json.dumps(state))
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
        walk(device, LEFT, [STEAM], "at the right-hand end, swipe left stays on")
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

        section("Swipe up and the menu")
        state = swipe(device, UP)
        check(state["screen"] == MENU, "swipe up opens the menu", json.dumps(state))
        shot("4-menu-without-grind")
        state = swipe(device, MENU_LEFT)
        check(state["screen"] == MENU and state["mode"] == MODE_BREW, "a swipe left leaves the menu alone",
              json.dumps(state))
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
            state = swipe(device, stroke)
            check(state["active"] and state["screen"] == WATER and state["mode"] == MODE_WATER,
                  f"a swipe {name} leaves the running water alone", json.dumps(state))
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
            state = swipe(device, stroke)
            check(state["screen"] == BREW and state["mode"] == MODE_BREW,
                  f"a swipe {name} leaves the confirmation alone", json.dumps(state))
        device.console("tap " + START_ANYWAY)  # more than 0.7 s after the confirmation appeared
        device.console("wait 2000")
        state = modes(device)
        check(state["active"] and state["screen"] == STATUS, "a shot runs on the status screen", json.dumps(state))
        state = swipe(device, LEFT)
        check(state["active"] and state["screen"] == STATUS and state["mode"] == MODE_BREW,
              "a swipe left leaves the shot alone", json.dumps(state))
    finally:
        device.stop()
        shutil.rmtree(workdir, ignore_errors=True)

    print(f"\n{sim.checks - len(sim.failures)} of {sim.checks} checks passed")
    for failure in sim.failures:
        print("FAILED:", failure)
    return 1 if sim.failures else 0


if __name__ == "__main__":
    sys.exit(main())
