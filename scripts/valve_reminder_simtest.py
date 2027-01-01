#!/usr/bin/env python3
"""End-to-end check of how the steam valve reminder is drawn and asks (openspec/specs/steam-valve-reminder) against
the desktop simulator.

Starts the simulator three times, with the reminder's level as it is stored by default (2, ask first), at 1 (show)
and at 0 (off), steams, and reads the brew page's and the menu's warning row back (`ui`): that the reminder has its
own icon in the text colour and the steam switch's icon stays dark; that a brew asks first at the default and starts
at once at the other two; that a brew that went ahead clears it; and that the steam switch's own warning, at error
level, still shows the steam switch's icon in its error state beside it.

    pio run -e display-sim
    scripts/valve_reminder_simtest.py [--port 8097] [--shots DIR]

Python standard library only. Takes about a minute. Exits 0 when every check passes. The rule itself is covered case
by case in test/test_warning_policy. Set SDL_VIDEODRIVER=dummy to run it without a window.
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

BREW, STATUS, MENU, STEAM = 2, 3, 4, 5  # SCREEN_ID_* in eez/screens.h
LEFT, RIGHT, UP = "340 240 140 240", "140 240 340 240", "240 340 240 140"
WAKE, START = "240 390", "240 372"
START_ANYWAY = "335 372"  # on the brew page's confirmation
SETTLE = "wait 800"  # a start control ignores taps for 0.7 s after its page appears
REDRAW = "wait 3000"  # the display evaluates its warnings when it redraws, every 2.5 s when idle


def modes(device):
    return json.loads(device.console("modes"))


def run(args, name, nvs, body):
    """One simulator with `nvs` stored (no grinder, no welcome screen), woken into brew; `body(device, shot)`."""
    workdir = pathlib.Path(tempfile.mkdtemp(prefix="gm-valve-reminder-"))
    (workdir / "sim_data" / "nvs").mkdir(parents=True)
    stored = dict({"setup_ok": "1", "alt_relay": "0"}, **nvs)
    (workdir / "sim_data" / "nvs" / "controller.json").write_text(json.dumps(stored))
    device = sim.Device(args.program.resolve(), args.port, workdir)
    shots = args.shots.resolve() if args.shots else None

    def shot(still):
        if shots:
            shots.mkdir(parents=True, exist_ok=True)
            device.console(f"shot {shots / still}.bmp")
            sim.to_png(shots / f"{still}.bmp")

    try:
        device.start()
        device.console("wait 3000")
        device.console("tap " + WAKE)
        device.console("wait 1500")
        section(name)
        body(device, shot)
    finally:
        device.stop()
        shutil.rmtree(workdir, ignore_errors=True)


def steam_and_back(device):
    device.console("swipe " + LEFT)
    state = modes(device)
    check(state["screen"] == STEAM, "the machine steams", json.dumps(state))
    device.console("swipe " + RIGHT)
    device.console(REDRAW)
    check(modes(device)["screen"] == BREW, "and is back on the brew page")


def ask_first(device, shot):
    ui = device.ui()
    check(ui["valveIcon"] == 0 and ui["switchIcon"] == 0, "before steaming the row shows neither icon", str(ui))
    steam_and_back(device)
    ui = device.ui()
    check(ui["valveIcon"] == 1, "the reminder's own icon shows on the brew page", str(ui))
    check(ui["valveIconColor"] == ui["themeText"] and ui["themeText"] not in (ui["themeWarn"], ui["themeError"]),
          "in the text colour, not a warning's or an error's", str(ui))
    check(ui["switchIcon"] == 0, "and the steam switch's icon does not", str(ui))
    shot("reminder-brew-page")
    device.console("swipe " + UP)
    ui = device.ui()
    check(ui["screen"] == MENU and ui["valveIcon"] == 1 and ui["valveIconColor"] == ui["themeText"]
          and ui["switchIcon"] == 0, "the same on the menu", str(ui))
    device.console("tap 240 110")  # the menu's brew icon with three shown
    device.console("wait 1500")
    device.console("tap " + START)
    device.console("wait 1000")
    state = modes(device)
    check(not state["active"] and state["screen"] == BREW, "start asks first", json.dumps(state))
    shot("reminder-confirm")
    device.console("tap " + START_ANYWAY)  # more than 0.7 s after the confirmation appeared
    device.console("wait 2000")
    state = modes(device)
    check(state["active"] and state["screen"] == STATUS, "and the shot runs once confirmed", json.dumps(state))
    device.console("standby request")
    device.console("wait 2500")
    device.console("tap " + WAKE)
    device.console("wait 1500")
    device.console(REDRAW)
    ui = device.ui()
    check(ui["screen"] == BREW and ui["valveIcon"] == 0, "the brew that went ahead cleared the reminder", str(ui))

    section("The steam switch's own warning, at error level")
    device.console("controller steam-switch on")
    device.console(REDRAW)
    if modes(device)["screen"] != MENU:
        device.console("swipe " + UP)
        device.console("wait 1000")
    ui = device.ui()
    check(ui["screen"] == MENU and ui["switchIcon"] == 1 and ui["switchIconError"] == 1,
          "shows the steam switch's icon in its error state", str(ui))
    check(ui["valveIcon"] == 1 and ui["valveIconColor"] == ui["themeText"],
          "beside the reminder's, which steaming brought back, still in the text colour", str(ui))
    shot("reminder-and-steam-switch-menu")


def show(device, shot):
    steam_and_back(device)
    ui = device.ui()
    check(ui["valveIcon"] == 1 and ui["valveIconColor"] == ui["themeText"] and ui["switchIcon"] == 0,
          "the reminder's icon shows in the text colour", str(ui))
    device.console("tap " + START)
    device.console("wait 2000")
    state = modes(device)
    check(state["active"] and state["screen"] == STATUS, "and a brew starts without asking", json.dumps(state))


def off(device, shot):
    steam_and_back(device)
    ui = device.ui()
    check(ui["valveIcon"] == 0 and ui["switchIcon"] == 0, "no icon shows", str(ui))
    device.console("tap " + START)
    device.console("wait 2000")
    state = modes(device)
    check(state["active"] and state["screen"] == STATUS, "and a brew starts without asking", json.dumps(state))


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--program", default=sim.ROOT / ".pio" / "build" / "display-sim" / "program",
                        type=pathlib.Path)
    parser.add_argument("--port", default=8097, type=int)
    parser.add_argument("--shots", type=pathlib.Path, help="save a screenshot of the warning row in each state here")
    args = parser.parse_args()
    if not args.program.exists():
        raise SystemExit(f"{args.program} not found: run `pio run -e display-sim` first")

    run(args, "The level as stored by default (2): ask first", {"wl_switch": "2"}, ask_first)
    run(args, "Level 1: show", {"wl_valve": "1"}, show)
    run(args, "Level 0: off", {"wl_valve": "0"}, off)

    print(f"\n{sim.checks - len(sim.failures)} of {sim.checks} checks passed")
    for failure in sim.failures:
        print("FAILED:", failure)
    return 1 if sim.failures else 0


if __name__ == "__main__":
    sys.exit(main())
