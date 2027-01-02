#!/usr/bin/env python3
"""End-to-end check of the home controls (openspec/specs/home-controls) against the desktop simulator.

Starts the simulator with a fresh data folder and its console (sim/README.md), reads what the controls show (`home`)
and taps them where that says they are. Checks the stack and the page icons on each page (which pages, which is the
shown one, that the row lies over no label or image of the page), that a tap on an icon does nothing and a swipe can
start on one, that the brew page's two generated icons stay hidden, that profile, adjust and standby do what the icons
they replace do, that nothing shows in the adjust view, that a tap on flush and a hold on start open the flush caution
and pump nothing, that only standby is live while water runs, with the icons dim, and that it stops the water, and the
icons with a grinder configured.

    pio run -e display-sim
    scripts/home_controls_simtest.py [--port 8095] [--shots DIR] [--refill]

With --refill the Boiler Refill plugin is on, and standby from the steam page goes through the refill
(openspec/specs/boiler-refill). Run it both ways.

Python standard library only. Takes about a minute. Exits 0 when every check passes. Which is live when is covered case by
case in test/test_home_controls, and where the buttons sit is checked by scripts/eez/fork_edits.py. The simulator's mock machine is single-boiler, and
the brew page's warning confirmation is not raised here. Set SDL_VIDEODRIVER=dummy to run it without a window.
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

STANDBY, BREW, MENU, STEAM, WATER, PROFILE = 1, 2, 4, 5, 6, 9  # SCREEN_ID_* in eez/screens.h
MODE_STANDBY, MODE_BREW, MODE_STEAM, MODE_WATER, MODE_GRIND = 0, 1, 2, 3, 4  # src/display/core/constants.h
LEFT, RIGHT, UP = "340 200 140 200", "140 200 340 200", "240 340 240 140"  # clear of the side buttons
WAKE, START, ADJUST_DONE, MENU_BREW = "240 390", "240 372", "240 370", "240 110"
CAUTION_BACK, CAUTION_FLUSH = "165 370", "270 370"  # on the flush caution (flushPrompt in scripts/eez/fork_edits.py)
BUTTONS = ("profile", "adjust", "standby", "flush")


def modes(device):
    return json.loads(device.console("modes"))


def home(device):
    return json.loads(device.console("home"))


def icons(state):
    """The page icons as (modes in order, index of the shown page's, dim)."""
    return state["pageIcons"], state["shownPage"], state["dim"]


def shown(state):
    return [name for name in BUTTONS if state[name]["shown"]]


def live(state):
    return [name for name in BUTTONS if state[name]["live"]]


def tap(device, state, name):
    device.console(f"tap {state[name]['x']} {state[name]['y']}")
    device.console("wait 600")


def wake(device):
    device.console("tap " + WAKE)
    device.console("wait 1500")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--program", default=sim.ROOT / ".pio" / "build" / "display-sim" / "program",
                        type=pathlib.Path)
    parser.add_argument("--port", default=8095, type=int)
    parser.add_argument("--shots", type=pathlib.Path, help="save a screenshot of each page here")
    parser.add_argument("--refill", action="store_true",
                        help="run with the Boiler Refill plugin on: standby from steam then goes through the refill")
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

    workdir = pathlib.Path(tempfile.mkdtemp(prefix="gm-home-controls-"))
    (workdir / "sim_data" / "nvs").mkdir(parents=True)
    # No welcome screen, and no grinder on the spare relay: water, brew, steam.
    settings = {"setup_ok": "1", "alt_relay": "0"}
    if args.refill:
        settings.update({"bf_a": "1", "bf_su": "0"})  # the plugin, and no start-up fill
    (workdir / "sim_data" / "nvs" / "controller.json").write_text(json.dumps(settings))
    device = sim.Device(args.program.resolve(), args.port, workdir)
    try:
        device.start()
        device.console("wait 3000")

        section("Standby screen")
        state = home(device)
        check(not state["built"] and not shown(state) and state["pageIcons"] == [], "no button and no page icon",
              json.dumps(state))
        wake(device)

        section("Brew page")
        state = home(device)
        stack = state
        check(shown(state) == ["profile", "adjust", "standby", "flush"] and live(state) == shown(state),
              "profile, adjust, standby and flush are shown and live", json.dumps(state))
        check(state["flush"]["x"] < 140 and state["flush"]["y"] == state["adjust"]["y"],
              "flush is on the left, level with adjust", json.dumps(state))
        check(state["flush"]["amber"] and not state["standby"]["amber"],
              "flush is amber: a flush is recommended after waking", json.dumps(state))
        check(state["profile"]["y"] < state["adjust"]["y"] < state["standby"]["y"] and state["standby"]["x"] > 340,
              "they read from the top, on the right", json.dumps(state))
        check(icons(state) == ([MODE_WATER, MODE_BREW, MODE_STEAM], 1, False),
              "the page icons are water, brew and steam, and brew's is the shown one", json.dumps(state))
        check(state["pageIconsClear"], "the row of page icons lies over no label or image of the brew page")
        check(state["iconsHidden"], "the two generated icons are hidden")
        shot("brew")
        steam_icon = state["pageIconAt"][2]
        device.console(f"tap {steam_icon[0]} {steam_icon[1]}")
        device.console("wait 600")
        now = modes(device)
        check(now["screen"] == BREW and now["mode"] == MODE_BREW and not now["active"],
              "a tap on the steam icon does nothing", json.dumps(now))
        device.console("wait 6000")  # more than two idle redraws
        check(home(device)["iconsHidden"], "and stay hidden over later redraws")

        section("Profile and adjust")
        tap(device, state, "profile")
        check(modes(device)["screen"] == PROFILE, "profile opens the profile screen", json.dumps(modes(device)))
        check(not home(device)["built"], "no button and no page icon there")
        device.console("swipe " + UP)
        device.console("tap " + MENU_BREW)
        device.console("wait 600")
        check(modes(device)["screen"] == BREW and home(device)["built"], "back on the brew page the controls return")
        tap(device, state, "adjust")
        state = home(device)
        check(modes(device)["screen"] == BREW and not state["built"] and not shown(state) and state["pageIcons"] == [],
              "adjust opens the adjust view, which shows no button and no page icon", json.dumps(state))
        shot("brew-adjust-view")
        device.console("tap " + ADJUST_DONE)
        device.console("wait 600")
        state = home(device)
        check(shown(state) == ["profile", "adjust", "standby", "flush"],
              "its check mark brings the page and the controls back", json.dumps(state))

        section("Flush asks first (openspec/specs/flush-from-confirm)")
        device.console("wait 800")
        tap(device, state, "flush")
        ui, now = device.ui(), modes(device)
        check(ui["flushPrompt"] == 1 and not now["active"], "a tap on flush opens the caution and pumps nothing",
              f"{ui} {now}")
        state = home(device)
        check(not state["built"] and not shown(state), "no side button and no page icon over the caution", json.dumps(state))
        shot("flush-caution")
        device.console("swipe " + LEFT)
        ui, now = device.ui(), modes(device)
        check(ui["flushPrompt"] == 1 and now["screen"] == BREW and now["mode"] == MODE_BREW,
              "a swipe left leaves the caution alone", f"{ui} {now}")
        device.console("tap " + CAUTION_BACK)
        device.console("wait 800")
        check(device.ui()["flushPrompt"] == 0 and home(device)["built"], "back closes it and the controls return")
        device.console("hold " + START + " 700")
        ui, now = device.ui(), modes(device)
        check(ui["flushPrompt"] == 1 and not now["active"] and now["screen"] == BREW,
              "a hold on start opens the caution and pumps nothing", f"{ui} {now}")
        device.console("wait 800")  # the caution's Flush takes no press in its first 700 ms
        device.console("tap " + CAUTION_FLUSH)
        device.console("wait 1000")
        now = modes(device)
        check(now["active"], "its Flush pumps", json.dumps(now))
        for _ in range(40):
            if modes(device)["screen"] == BREW and not modes(device)["active"]:
                break
            device.console("wait 500")
        state = home(device)
        check(modes(device)["screen"] == BREW and "flush" in shown(state) and not state["flush"]["amber"],
              "after the flush the button is there and no longer amber", json.dumps(state))
        shot("brew-after-flush")

        section("Steam page")
        water_icon, steam_icon = state["pageIconAt"][0], state["pageIconAt"][2]
        device.console(f"swipe {steam_icon[0]} {steam_icon[1]} {water_icon[0] - 40} {water_icon[1]}")  # along the row
        state = home(device)
        check(modes(device)["screen"] == STEAM and shown(state) == ["standby"] and live(state) == ["standby"],
              "only standby, live", json.dumps(state))
        check((state["standby"]["x"], state["standby"]["y"]) == (stack["standby"]["x"], stack["standby"]["y"]),
              "in the same place as on brew")
        check(icons(state) == ([MODE_WATER, MODE_BREW, MODE_STEAM], 2, False),
              "a swipe left that starts on the page icons shows steam, and the steam icon is the shown one",
              json.dumps(state))
        check(state["pageIconsClear"], "the row lies over no label or image of the steam page")
        shot("steam")
        device.console("wait 800")
        tap(device, state, "standby")
        device.console("wait 1000")
        now = modes(device)
        if args.refill:
            # openspec/specs/boiler-refill: standby from steam leaves steam first, and follows the refill (5 s).
            check(now["screen"] == BREW and now["mode"] == MODE_BREW and now["active"],
                  "a tap on standby shows the brew page while the boiler refills", json.dumps(now))
            device.console("wait 6000")
            now = modes(device)
        check(now["screen"] == STANDBY and now["mode"] == MODE_STANDBY, "a tap on standby puts the machine in standby",
              json.dumps(now))
        wake(device)

        section("Water page, and while water runs")
        device.console("swipe " + RIGHT)
        state = home(device)
        check(modes(device)["screen"] == WATER and shown(state) == ["standby"], "only standby", json.dumps(state))
        check(icons(state) == ([MODE_WATER, MODE_BREW, MODE_STEAM], 0, False), "the water icon is the shown one",
              json.dumps(state))
        check(state["pageIconsClear"], "the row lies over no label or image of the water page")
        shot("water")
        device.console("wait 800")  # a start control ignores taps for 0.7 s after its page appears
        device.console("tap " + START)
        device.console("wait 600")
        state = home(device)
        check(modes(device)["active"] and live(state) == ["standby"] and icons(state)[1:] == (0, True),
              "water runs: standby is live, and the page icons are dim with water's still the shown one",
              json.dumps(state))
        check(state["pageIconsClear"], "the row lies over no label or image while water runs")
        shot("water-running")
        tap(device, state, "standby")
        device.console("wait 1000")
        now = modes(device)
        check(not now["active"] and now["mode"] == MODE_STANDBY and now["screen"] == STANDBY,
              "a tap on standby stops the water and puts the machine in standby", json.dumps(now))

        section("Grinder configured: four pages")
        device.console("altrelay 1")
        device.console("wait 3000")
        wake(device)
        state = home(device)
        check(icons(state) == ([MODE_GRIND, MODE_WATER, MODE_BREW, MODE_STEAM], 2, False),
              "four page icons on brew (grind, water, brew, steam), the third the shown one", json.dumps(state))
        check(state["pageIconsClear"], "the row of four lies over no label or image of the brew page")
        shot("brew-grind-offered")
        device.console("swipe " + RIGHT)
        state = home(device)
        check(icons(state)[1] == 1 and state["pageIconsClear"], "on water the second is the shown one, and the row is clear",
              json.dumps(state))
        shot("water-grind-offered")
        device.console("swipe " + RIGHT)
        state = home(device)
        check(icons(state) == ([MODE_GRIND, MODE_WATER, MODE_BREW, MODE_STEAM], 0, False) and shown(state) == ["standby"],
              "on grind the first is the shown one, and standby is there", json.dumps(state))
        check(state["pageIconsClear"], "the row lies over no label or image of the grind page, whose title sits lower")
        shot("grind")
        device.console("swipe " + LEFT)
        device.console("swipe " + LEFT)
        device.console("swipe " + LEFT)
        state = home(device)
        check(modes(device)["screen"] == STEAM and icons(state)[1] == 3 and state["pageIconsClear"],
              "on steam the fourth is the shown one, and the row is clear", json.dumps(state))
        shot("steam-grind-offered")
    finally:
        device.stop()
        shutil.rmtree(workdir, ignore_errors=True)

    print(f"\n{sim.checks - len(sim.failures)} of {sim.checks} checks passed")
    for failure in sim.failures:
        print("FAILED:", failure)
    return 1 if sim.failures else 0


if __name__ == "__main__":
    sys.exit(main())
