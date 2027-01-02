#!/usr/bin/env python3
"""End-to-end check of the touch guards (openspec/specs/touch-guards) against the desktop simulator.

Starts the simulator with a fresh data folder and its console (sim/README.md) and drags and taps a simulated finger.
Checks that a drag is not a tap (on standby, on the start control, and for a swipe at an end page that begins on the
start control), that a press which moves a little still is one, and that wake, start and standby ignore a tap in the
first 0.7 s after their screen appears and take one after it.

    pio run -e display-sim
    scripts/touch_guards_simtest.py [--port 8094]

Python standard library only. Takes about half a minute. Exits 0 when every check passes. The limit's edge and the
clock's wrap are covered in test/test_touch_guard. The console's taps are at least 0.52 s apart, so "too early" here
is a tap about 0.4 s after a screen appears. Set SDL_VIDEODRIVER=dummy to run it without a window.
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

STANDBY, BREW, STATUS, WATER = 1, 2, 3, 6  # SCREEN_ID_* in eez/screens.h
MODE_STANDBY, MODE_BREW, MODE_WATER = 0, 1, 3  # src/display/core/constants.h
START = "240 372"
RIGHT = "140 200 340 200"
SETTLE = "wait 900"  # longer than SETTLE_MS in src/display/core/TouchGuard.h


def modes(device):
    return json.loads(device.console("modes"))


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--program", default=sim.ROOT / ".pio" / "build" / "display-sim" / "program",
                        type=pathlib.Path)
    parser.add_argument("--port", default=8094, type=int)
    args = parser.parse_args()
    if not args.program.exists():
        raise SystemExit(f"{args.program} not found: run `pio run -e display-sim` first")

    workdir = pathlib.Path(tempfile.mkdtemp(prefix="gm-touch-guards-"))
    (workdir / "sim_data" / "nvs").mkdir(parents=True)
    # No welcome screen, and no grinder on the spare relay: water is the left-hand end page.
    (workdir / "sim_data" / "nvs" / "controller.json").write_text(json.dumps({"setup_ok": "1", "alt_relay": "0"}))
    device = sim.Device(args.program.resolve(), args.port, workdir)
    try:
        device.start()
        device.console("wait 3000")

        section("Wake")
        device.console("swipe 140 372 340 372")
        device.console("wait 1000")
        state = modes(device)
        check(state["screen"] == STANDBY and state["mode"] == MODE_STANDBY, "a drag across standby does not wake it",
              json.dumps(state))
        device.console("tap " + START)  # wakes; the brew page's start control appears under the finger
        device.console("tap " + START)  # about 0.4 s after the page appeared
        device.console("wait 1000")
        state = modes(device)
        check(state["screen"] == BREW and not state["active"],
              "a tap wakes it, and a second tap on start too soon after starts no shot", json.dumps(state))

        section("A drag that ends on a control")
        device.console(SETTLE)
        device.console("swipe 310 360 240 360")  # from bare screen onto start; LVGL hands the press to start on the way
        device.console("wait 1000")
        state = modes(device)
        check(not state["active"] and state["screen"] != STATUS,
              "a 70 px drag from bare screen that lifts on start starts no shot", json.dumps(state))
        if state["screen"] != BREW:  # the drag is also a swipe left
            device.console("swipe 140 200 340 200")
            device.console(SETTLE)

        section("A drag is not a hold")
        device.console(SETTLE)
        device.console("swipe 240 372 120 372 1500")  # off start, slowly: 0.4 s pass long before it is far
        device.console("wait 800")
        state, ui = modes(device), device.ui()
        check(ui["flushPrompt"] == 0 and not state["active"],
              "a slow drag that begins on start opens no flush caution and starts nothing", f"{ui} {state}")
        if state["screen"] != BREW:  # the drag is also a swipe left
            device.console("swipe 140 200 340 200")
            device.console(SETTLE)
        device.console("hold 240 372 700")
        ui = device.ui()
        check(ui["flushPrompt"] == 1, "a hold on start still opens it", str(ui))
        device.console("tap 165 370")  # the caution's back (flushPrompt in scripts/eez/fork_edits.py)
        device.console("wait 800")
        check(device.ui()["flushPrompt"] == 0, "and its back closes it")

        section("Start, on the water page")
        device.console("swipe " + RIGHT)
        device.console(SETTLE)
        check(modes(device)["screen"] == WATER, "on the water page")
        for stroke, what in (("240 372 270 372", "a 30 px drag on start starts nothing"),
                             ("240 372 280 372", "nor a 40 px one"),
                             ("240 372 440 372", "nor a swipe right that begins on start, at the left-hand end")):
            device.console("swipe " + stroke)
            state = modes(device)
            check(state["screen"] == WATER and state["mode"] == MODE_WATER and not state["active"], what,
                  json.dumps(state))
        device.console("swipe 240 372 248 372")
        state = modes(device)
        check(state["active"], "a press that moves 8 px is a tap: water runs", json.dumps(state))
        device.console("swipe 240 372 300 372")
        state = modes(device)
        check(state["active"], "a drag on the stop control does not stop it", json.dumps(state))
        device.console("tap " + START)
        device.console("wait 500")
        check(not modes(device)["active"], "a tap stops it")

        section("Standby")
        home = json.loads(device.console("home"))
        standby = f"{home['standby']['x']} {home['standby']['y']}"
        device.console("tap " + standby)  # sleeps
        device.console("tap 240 240")  # about 0.4 s after the standby screen appeared
        device.console("wait 1000")
        state = modes(device)
        check(state["screen"] == STANDBY and state["mode"] == MODE_STANDBY,
              "a touch too soon after standby does not wake it again", json.dumps(state))
        device.console("tap 240 240")
        device.console("wait 1500")
        state = modes(device)
        check(state["screen"] == BREW and state["mode"] == MODE_BREW, "a later tap does", json.dumps(state))
        device.console("tap " + standby)  # about 1.5 s after the brew page appeared
        device.console("wait 1000")
        check(modes(device)["mode"] == MODE_STANDBY, "standby takes a tap once its page has settled")
        device.console("tap 240 240")
        device.console("tap " + standby)  # about 0.4 s after the brew page appeared
        device.console("wait 1000")
        state = modes(device)
        check(state["screen"] == BREW and state["mode"] == MODE_BREW, "and ignores one too soon after a wake",
              json.dumps(state))

        section("A slide along a switch")
        device.console("wait 1500")
        device.console("screen info")
        device.console("wait 1000")
        device.console("tap 240 320")  # the QR code opens the pairing panel
        device.console("wait 800")
        check(device.ui()["topLayer"] == 1, "the pairing panel is open", str(device.ui()))
        switch = "354 286"  # "Require pairing" (PairingOverlay.cpp)
        before = device.pairing()["required"]
        device.console("swipe 334 286 374 286")  # 40 px along it
        device.console("wait 800")
        check(device.pairing()["required"] == before, "a 40 px slide along the switch leaves it as it was",
              str(device.pairing()))
        device.console("tap " + switch)
        device.console("wait 500")
        check(device.pairing()["required"] != before, "a tap on it changes it", str(device.pairing()))
        device.console("tap " + switch)
        device.console("wait 500")
        check(device.pairing()["required"] == before, "and a second tap changes it back", str(device.pairing()))
    finally:
        device.stop()
        shutil.rmtree(workdir, ignore_errors=True)

    print(f"\n{sim.checks - len(sim.failures)} of {sim.checks} checks passed")
    for failure in sim.failures:
        print("FAILED:", failure)
    return 1 if sim.failures else 0


if __name__ == "__main__":
    sys.exit(main())
