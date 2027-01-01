#!/usr/bin/env python3
"""Checks the flush caution on its own (openspec/specs/flush-from-confirm) against the desktop simulator.

`DefaultUI::askFlush` is what a flush button on the brew screen, and the hold on the start button, will call.
Nothing on the screens calls it yet, so the simulator's console does (`flush ask`). The script opens the caution,
answers it with back and with "Flush", taps "Flush" too soon, and asks where it must not open.

    pio run -e display-sim
    scripts/flush_prompt_simtest.py [--port 8097] [--shots DIR]

Takes about 40 s. Python standard library only. Exits 0 when every check passes. Run by hand, not by CI.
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
BACK = "tap 165 370"   # FlushPrompt.cpp: BACK_X -75, ROW_Y 130 from the centre of a 480 px screen
FLUSH = "tap 270 370"  # FLUSH_X 30
ARM_S = 0.7            # ARM_MS


def wait_for(predicate, seconds):
    deadline = time.time() + seconds
    while time.time() < deadline:
        if predicate():
            return True
        time.sleep(0.25)
    return predicate()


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
