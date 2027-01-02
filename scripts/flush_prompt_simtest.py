#!/usr/bin/env python3
"""Checks the flush answer on the confirm step and the flush caution on its own (openspec/specs/flush-from-confirm)
against the desktop simulator.

The confirm step: with "Flush recommended" listed it offers "Flush" between back and start, which move apart; a press
in the first 700 ms does nothing; back closes it and "Flush" flushes; and without a flush to offer back and start are
where upstream puts them.

The caution on its own: `DefaultUI::askFlush` is what the hold on the start button calls and a flush button on the
brew screen will; the simulator's console calls it too (`flush ask`). The script opens the caution, answers it with
back and with "Flush", taps "Flush" too soon, and asks where it must not open.

    pio run -e display-sim
    scripts/flush_prompt_simtest.py [--port 8097] [--shots DIR]

Takes about a minute. Python standard library only. Exits 0 when every check passes. CI runs it (fork-ci.yml).
"""

import argparse
import json
import pathlib
import shutil
import sys
import tempfile
import time

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import client_auth_simtest as sim  # noqa: E402  the simulator harness
from client_auth_simtest import check, section  # noqa: E402

STANDBY, BREW, STATUS, MENU = 1, 2, 3, 4
WAKE = "tap 240 240"
MENU_BUTTON = "tap 240 450"
BACK = "tap 165 370"   # flushPrompt in scripts/eez/fork_edits.py: 75 px left of the centre, on the buttons' row
FLUSH = "tap 270 370"  # 30 px right of it
ARM_S = 0.7            # SETTLE_MS in TouchGuard.h
START = "tap 240 372"  # the brew page's start button
CONFIRM_FLUSH = "tap 240 370"        # on the confirm step, between back and start
CONFIRM_BACK_SPREAD = "tap 145 370"  # back while the flush is offered
CONFIRM_BACK = "tap 190 370"         # back where upstream puts it


def wait_for(predicate, seconds):
    deadline = time.time() + seconds
    while time.time() < deadline:
        if predicate():
            return True
        time.sleep(0.25)
    return predicate()


def hit(device, x):
    """The area that takes a press at x on the buttons' row."""
    return json.loads(device.console(f"hit {x} 370")).get("area")


def shot(device, shots, name):
    if shots:
        device.console(f"shot {shots / name}.bmp")
        sim.to_png(shots / f"{name}.bmp")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--program", default=sim.ROOT / ".pio" / "build" / "display-sim" / "program", type=pathlib.Path)
    parser.add_argument("--port", default=8097, type=int)
    parser.add_argument("--shots", type=pathlib.Path, help="save screenshots here")
    args = parser.parse_args()
    if not args.program.exists():
        raise SystemExit(f"{args.program} not found: run `pio run -e display-sim` first")
    shots = args.shots.resolve() if args.shots else None
    if shots:
        shots.mkdir(parents=True, exist_ok=True)

    workdir = pathlib.Path(tempfile.mkdtemp(prefix="gm-flush-prompt-"))
    (workdir / "sim_data" / "nvs").mkdir(parents=True)
    (workdir / "sim_data" / "nvs" / "controller.json").write_text(json.dumps({"setup_ok": "1"}))
    device = sim.Device(args.program.resolve(), args.port, workdir)
    try:
        device.start()
        wait_for(lambda: device.ui()["screen"] == STANDBY, 10)

        section("Where it must not open")
        device.console("flush ask")
        check(device.ui()["flushPrompt"] == 0, "not on the standby screen")

        time.sleep(0.9)  # as below: the standby screen has only just appeared
        device.console(WAKE)
        check(wait_for(lambda: device.ui()["screen"] == BREW, 5), "the brew screen shows")

        section("The confirm step offers the flush")
        device.console("swipe 340 240 140 240")  # into steam mode and back: the steam valve reminder then asks
        device.console("swipe 140 240 340 240")
        device.console("wait 3000")  # the display evaluates its warnings when it redraws, every 2.5 s when idle
        device.console(START)
        device.console(CONFIRM_FLUSH)  # at once: the button lies where start is, and a double tap must not flush
        ui = device.ui()
        check(ui["brewConfirm"] == 1 and ui["screen"] == BREW, "a press in the first 700 ms does not flush", str(ui))
        time.sleep(ARM_S + 0.2)
        areas = [hit(device, x) for x in (145, 240, 335)]
        check(areas == [[125, 350, 164, 389], [192, 350, 287, 389], [315, 350, 354, 389]],
              "back, Flush and start are 95 px apart on one row", str(areas))
        shot(device, shots, "confirm-with-flush")
        device.console(CONFIRM_BACK_SPREAD)
        ui = device.ui()
        check(ui["brewConfirm"] == 0 and ui["screen"] == BREW, "back, moved out, closes the step", str(ui))
        device.console(START)
        time.sleep(ARM_S + 0.2)
        device.console(CONFIRM_FLUSH)
        check(wait_for(lambda: device.ui()["screen"] == STATUS, 3), "Flush runs the flush")
        check(device.ui()["brewConfirm"] == 0, "and the step is closed")
        check(wait_for(lambda: device.ui()["screen"] == BREW, 15), "the brew screen is back after the flush")

        section("The confirm step without a flush to offer")
        time.sleep(ARM_S + 0.2)
        device.console(START)
        time.sleep(ARM_S + 0.2)
        ui = device.ui()
        check(ui["brewConfirm"] == 1, "the reminder still asks", str(ui))
        areas = [hit(device, x) for x in (190, 240, 290)]
        check(areas[0] == [170, 350, 209, 389] and areas[2] == [270, 350, 309, 389],
              "back and start are where upstream puts them", str(areas))
        check(areas[1] == [50, 50, 429, 429], "with nothing between them but the step itself", str(areas))
        shot(device, shots, "confirm-without-flush")
        device.console(CONFIRM_BACK)
        ui = device.ui()
        check(ui["brewConfirm"] == 0 and ui["screen"] == BREW, "back closes it", str(ui))

        section("Back")
        device.console("flush ask")
        ui = device.ui()
        check(ui["flushPrompt"] == 1 and ui["screen"] == BREW, "the caution opens on the brew screen", str(ui))
        shot(device, shots, "flush-prompt")
        device.console(BACK)
        ui = device.ui()
        check(ui["flushPrompt"] == 0 and ui["screen"] == BREW, "back closes it and starts nothing", str(ui))

        section("Too soon")
        device.console("flush ask")
        device.console(FLUSH)  # the console taps at once: inside the first 700 ms
        ui = device.ui()
        check(ui["flushPrompt"] == 1 and ui["screen"] == BREW, "a press in the first 700 ms does not flush", str(ui))

        section("Flush")
        time.sleep(ARM_S)
        device.console(FLUSH)
        check(wait_for(lambda: device.ui()["screen"] == STATUS, 3), "the flush runs")
        check(device.ui()["flushPrompt"] == 0, "the caution is closed")
        device.console("flush ask")
        check(device.ui()["flushPrompt"] == 0, "it does not open while a process runs")
        check(wait_for(lambda: device.ui()["screen"] == BREW, 15), "the brew screen is back after the flush")
        check(device.ui()["flushPrompt"] == 0, "without the caution")
        shot(device, shots, "after-flush")

        section("Leaving the brew screen")
        device.console("flush ask")
        check(device.ui()["flushPrompt"] == 1, "open again")
        device.console("screen standby")
        check(wait_for(lambda: device.ui()["screen"] == STANDBY, 5), "the display leaves the brew screen")
        check(device.ui()["flushPrompt"] == 0, "which closes it")
        time.sleep(0.9)  # wake ignores taps for 0.7 s after the standby screen appears (spec touch-guards)
        device.console(WAKE)
        check(wait_for(lambda: device.ui()["screen"] == BREW, 5), "back on the brew screen")
        check(device.ui()["flushPrompt"] == 0, "it is not there on return")
        shot(device, shots, "brew-screen-on-return")
    finally:
        device.stop()
        shutil.rmtree(workdir, ignore_errors=True)
    print(f"\n{sim.checks - len(sim.failures)} of {sim.checks} checks passed")
    for failure in sim.failures:
        print("FAILED:", failure)
    return 1 if sim.failures else 0


if __name__ == "__main__":
    sys.exit(main())
