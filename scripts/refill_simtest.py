#!/usr/bin/env python3
"""Checks the boiler refill after steaming (openspec/specs/boiler-refill) against the desktop simulator.

With the Boiler Refill plugin on: leaving steam for brew, water and standby refills; the brew, water and grind pages
name the refill; standby waits for one that runs; another mode ends the wait; a controller error does not wait; hot water
is not a refill. Then the standby timeout in steam mode, and the plugin off.

The simulator has no boiler: this shows what the display decides and commands, not what the water does.

    pio run -e display-sim
    scripts/refill_simtest.py [--port 8096] [--shots DIR]

Takes about four minutes: the 5 s refill and the 30 s limit are the real ones. Python standard library only. Exits 0 when every check
passes. Run by hand, not by CI.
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

STANDBY_SCREEN, BREW_SCREEN, MENU_SCREEN, STEAM_SCREEN, WATER_SCREEN = 1, 2, 4, 5, 6
STANDBY, BREW, STEAM, WATER, GRIND = 0, 1, 2, 3, 4
MAX_REFILL_S = 30  # MAX_REFILL_MS in RefillTime.h
REFILL_S = 5  # the plugin's default "On steam deactivate" time

TAP = {
    "wake": "tap 240 240",
    "menu": "tap 240 450",        # the chevron at the bottom of a mode page
    "menu brew": "tap 140 140",
    "menu steam": "tap 335 135",
    "menu water": "tap 335 330",
    "menu grind": "tap 145 330",
    "standby": "tap 368 333",     # the home controls' standby button on a mode page
    "bottom button": "tap 240 370",  # start on brew and grind, start or stop on water
    "to steam": "swipe 340 240 140 240",  # from the brew page, the page to its right
    "to brew": "swipe 140 240 340 240",   # from the steam page, the page to its left
}


def wait_for(predicate, seconds):
    deadline = time.time() + seconds
    while time.time() < deadline:
        if predicate():
            return True
        time.sleep(0.2)
    return predicate()


class Machine:
    """One simulator run with its own settings."""

    def __init__(self, args, settings):
        self.workdir = pathlib.Path(tempfile.mkdtemp(prefix="gm-refill-"))
        (self.workdir / "sim_data" / "nvs").mkdir(parents=True)
        (self.workdir / "sim_data" / "nvs" / "controller.json").write_text(json.dumps({"setup_ok": "1", **settings}))
        self.device = sim.Device(args.program.resolve(), args.port, self.workdir)
        self.shots = args.shots.resolve() if args.shots else None

    def __enter__(self):
        self.device.start()
        wait_for(lambda: self.ui()["screen"] == STANDBY_SCREEN, 10)
        time.sleep(4)  # the wake tap is refused until the mock controller is connected and ready
        return self

    def __exit__(self, *_):
        self.device.stop()
        shutil.rmtree(self.workdir, ignore_errors=True)

    def ui(self):
        return self.device.ui()

    def tap(self, *names):
        for name in names:
            self.device.console(TAP[name])
            self.device.console("wait 900")  # the touch guards drop commanding taps for 0.7 s after a screen appears

    def shot(self, name):
        if self.shots:
            self.shots.mkdir(parents=True, exist_ok=True)
            self.device.console(f"shot {self.shots / name}.bmp")
            sim.to_png(self.shots / f"{name}.bmp")

    def active(self):
        return json.loads(self.device.console("modes"))["active"]

    def steam(self):
        """From the brew page, with nothing running, into steam mode."""
        self.tap("to steam")
        ok = wait_for(lambda: self.ui()["mode"] == STEAM and self.ui()["screen"] == STEAM_SCREEN, 5)
        check(ok, "in steam mode", str(self.ui()))

    def change_mode(self, mode):
        """What the web UI's mode switch sends."""
        status, sock = self.device.websocket("/ws")
        check(status == 101, "web socket opens", str(status))
        sock.send(json.dumps({"tp": "req:change-mode", "mode": mode}))
        time.sleep(0.5)
        sock.close()

    def settle(self):
        """Back to the brew page in brew mode with nothing running."""
        wait_for(lambda: self.ui()["refill"] == 0, REFILL_S + 3)
        if self.ui()["mode"] == STANDBY:
            self.tap("wake")
        if self.ui()["mode"] != BREW or self.ui()["screen"] != BREW_SCREEN:
            self.tap("menu", "menu brew")
            wait_for(lambda: self.ui()["refill"] == 0, REFILL_S + 3)
        wait_for(lambda: self.ui()["screen"] == BREW_SCREEN and self.ui()["mode"] == BREW, 5)


def plugin_on(machine):
    m = machine
    m.tap("wake")
    check(wait_for(lambda: m.ui()["screen"] == BREW_SCREEN, 5), "awake on the brew page")
    check(m.ui()["refill"] == 0, "no refill runs at rest", str(m.ui()))

    section("Steam to brew: the refill runs to its end and the brew page names it")
    m.steam()
    started = time.time()
    m.tap("to brew")
    ui = m.ui()
    check(ui["refill"] == 1 and ui["mode"] == BREW and ui["screen"] == BREW_SCREEN, "leaving steam starts the refill", str(ui))
    check(ui["refillNotice"] == 1, "the brew page shows the notice", str(ui))
    check(ui["standbyFollows"] == 0, "no standby is waiting")
    m.shot("refill-on-brew-page")
    m.tap("menu", "menu brew")
    ui = m.ui()
    check(ui["refill"] == 1 and ui["screen"] == BREW_SCREEN, "opening the menu and choosing brew does not stop it", str(ui))
    check(wait_for(lambda: m.ui()["refill"] == 0, REFILL_S + 2), "the refill ends")
    ran = time.time() - started
    check(REFILL_S - 1.5 <= ran <= REFILL_S + 2.5, "after about the configured 5 s", f"{ran:.1f} s")
    ui = m.ui()
    check(ui["mode"] == BREW and ui["screen"] == BREW_SCREEN and ui["refillNotice"] == 0, "and the brew page is as before", str(ui))
    m.shot("brew-page-after-refill")

    section("Standby asked for in steam mode refills first")
    m.steam()
    m.tap("standby")
    ui = m.ui()
    check(ui["mode"] == BREW and ui["refill"] == 1 and ui["standbyFollows"] == 1, "steam is left, the refill runs, standby waits", str(ui))
    check(wait_for(lambda: m.ui()["screen"] == BREW_SCREEN, 3), "the brew page shows meanwhile")
    m.shot("refill-standby-follows")
    check(wait_for(lambda: m.ui()["mode"] == STANDBY, REFILL_S + 3), "standby follows the refill")
    ui = m.ui()
    check(ui["refill"] == 0 and ui["standbyFollows"] == 0, "nothing is left running or waiting", str(ui))
    check(wait_for(lambda: m.ui()["screen"] == STANDBY_SCREEN, 3), "the standby screen shows")
    m.settle()

    section("The standby button during a refill waits for it")
    m.steam()
    m.tap("to brew")
    check(m.ui()["refill"] == 1, "the refill runs on the brew page")
    m.tap("standby")
    ui = m.ui()
    check(ui["refill"] == 1 and ui["standbyFollows"] == 1 and ui["mode"] == BREW, "the refill runs on and standby waits", str(ui))
    check(wait_for(lambda: m.ui()["mode"] == STANDBY, REFILL_S + 3), "standby follows")
    m.settle()

    section("The start button does nothing during a refill")
    m.steam()
    m.tap("to brew")
    m.tap("bottom button")
    ui = m.ui()
    check(ui["refill"] == 1 and ui["screen"] == BREW_SCREEN, "no brew starts and the refill runs on", str(ui))
    m.settle()

    section("Opening the menu during the wait does not cancel the standby")
    m.steam()
    m.tap("standby")
    check(m.ui()["standbyFollows"] == 1, "standby waits for the refill")
    m.tap("menu")
    ui = m.ui()
    check(ui["screen"] == MENU_SCREEN and ui["refill"] == 1, "the menu shows and the refill runs on", str(ui))
    check(ui["standbyFollows"] == 1, "standby still waits", str(ui))
    check(wait_for(lambda: m.ui()["mode"] == STANDBY, REFILL_S + 3), "and follows the refill", str(m.ui()))
    m.settle()

    section("Another mode during the wait cancels the standby")
    m.steam()
    m.device.console("standby request")
    wait_for(lambda: m.ui()["screen"] == BREW_SCREEN, 3)
    m.tap("menu", "menu steam")
    ui = m.ui()
    check(ui["mode"] == STEAM and ui["standbyFollows"] == 0, "steam mode again, nothing waiting", str(ui))
    time.sleep(REFILL_S + 1)
    check(m.ui()["mode"] == STEAM, "still in steam mode after the refill would have ended", str(m.ui()))
    m.settle()

    section("Brew asked for during the wait cancels the standby")
    m.steam()
    m.device.console("standby request")
    check(m.ui()["standbyFollows"] == 1, "standby waits for the refill")
    m.change_mode(BREW)  # the web UI's Brew: stops the refill and asks for the mode the machine is already in
    ui = m.ui()
    check(ui["refill"] == 0 and ui["standbyFollows"] == 0, "the refill is stopped and nothing waits", str(ui))
    time.sleep(1.5)
    check(m.ui()["mode"] == BREW, "the machine stays in brew mode", str(m.ui()))
    m.settle()
    m.steam()
    m.device.console("standby request")
    wait_for(lambda: m.ui()["screen"] == BREW_SCREEN, 3)
    m.tap("menu", "menu brew")  # the touch screen's way of asking for brew
    check(m.ui()["standbyFollows"] == 0, "menu then brew cancels it too", str(m.ui()))
    time.sleep(REFILL_S + 1)
    check(m.ui()["mode"] == BREW, "still in brew mode after the refill has ended", str(m.ui()))

    section("A grind cannot be started during a refill")
    m.steam()
    m.tap("menu", "menu grind")
    ui = m.ui()
    check(ui["mode"] == GRIND and ui["refill"] == 1, "steam to grind starts the refill, in grind mode", str(ui))
    check(ui["refillNotice"] == 1, "the grind page shows the notice", str(ui))
    m.shot("refill-on-grind-page")
    tares = ui["scaleTares"]
    m.tap("bottom button")
    ui = m.ui()
    check(ui["grind"] == 0 and ui["refill"] == 1, "nothing grinds and the refill runs on", str(ui))
    check(ui["scaleTares"] == tares, "and no grind start was announced", f"{ui['scaleTares'] - tares} announced")
    check(wait_for(lambda: m.ui()["refill"] == 0, REFILL_S + 2), "the refill ends")
    m.tap("bottom button")
    ui = m.ui()
    check(ui["grind"] == 1 and ui["scaleTares"] == tares + 1, "then the start works", str(ui))
    m.tap("bottom button")
    m.settle()

    section("Steam to water: the refill runs and the water page names it")
    m.steam()
    m.tap("menu", "menu water")
    ui = m.ui()
    check(ui["mode"] == WATER and ui["refill"] == 1, "the refill runs in water mode", str(ui))
    check(ui["screen"] == WATER_SCREEN and ui["refillNotice"] == 1, "the water page shows the notice", str(ui))
    m.shot("refill-on-water-page")
    check(wait_for(lambda: m.ui()["refill"] == 0, REFILL_S + 2), "the refill ends")
    check(m.ui()["refillNotice"] == 0, "and the notice goes")
    m.settle()

    section("The water button during a refill stops it and starts no water")
    m.steam()
    m.tap("menu", "menu water")
    check(m.ui()["refill"] == 1, "the refill runs on the water page")
    m.tap("bottom button")
    ui = m.ui()
    check(ui["refill"] == 0 and not m.active(), "the first tap stops the pump", str(ui))
    check(ui["refillNotice"] == 0 and ui["mode"] == WATER, "the notice goes; water mode stays", str(ui))
    m.tap("bottom button")
    ui = m.ui()
    check(m.active() and ui["refill"] == 0 and ui["refillNotice"] == 0, "the second tap starts hot water, which is not a refill", str(ui))
    m.tap("bottom button")
    check(not m.active(), "and the third stops it")
    m.settle()

    section("A controller error does not wait")
    m.steam()
    m.device.console("standby request")
    check(m.ui()["refill"] == 1, "a refill runs with standby waiting")
    m.device.console("controller error 4")
    check(wait_for(lambda: m.ui()["mode"] == STANDBY and m.ui()["refill"] == 0, 2), "standby at once, pump run ended", str(m.ui()))


def timeout(machine):
    m = machine
    m.tap("wake")
    wait_for(lambda: m.ui()["screen"] == BREW_SCREEN, 5)
    m.steam()
    check(wait_for(lambda: m.ui()["refill"] == 1, 25), "the timeout leaves steam through the refill", str(m.ui()))
    ui = m.ui()
    check(ui["mode"] == BREW and ui["standbyFollows"] == 1, "brew mode, standby waiting", str(ui))
    check(wait_for(lambda: m.ui()["mode"] == STANDBY, REFILL_S + 3), "standby follows")


def long_time(machine):
    m = machine
    m.tap("wake")
    wait_for(lambda: m.ui()["screen"] == BREW_SCREEN, 5)
    m.steam()
    started = time.time()
    m.tap("to brew")
    check(m.ui()["refill"] == 1, "the refill runs")
    check(wait_for(lambda: m.ui()["refill"] == 0, MAX_REFILL_S + 4), "it ends")
    ran = time.time() - started
    check(MAX_REFILL_S - 2 <= ran <= MAX_REFILL_S + 3, "after 30 s, not the 60 s configured", f"{ran:.1f} s")


def negative_time(machine):
    m = machine
    m.tap("wake")
    wait_for(lambda: m.ui()["screen"] == BREW_SCREEN, 5)
    m.steam()
    m.tap("to brew")
    check(m.ui()["refill"] == 0, "no refill runs for a negative time", str(m.ui()))


def plugin_off(machine):
    m = machine
    m.tap("wake")
    wait_for(lambda: m.ui()["screen"] == BREW_SCREEN, 5)
    m.steam()
    m.tap("to brew")
    check(m.ui()["refill"] == 0, "no refill after steam", str(m.ui()))
    m.steam()
    m.device.console("standby request")
    ui = m.ui()
    check(ui["mode"] == STANDBY and ui["standbyFollows"] == 0, "standby is immediate from steam mode", str(ui))


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--program", default=sim.ROOT / ".pio" / "build" / "display-sim" / "program", type=pathlib.Path)
    parser.add_argument("--port", default=8096, type=int)
    parser.add_argument("--shots", type=pathlib.Path, help="save screenshots here")
    args = parser.parse_args()
    if not args.program.exists():
        raise SystemExit(f"{args.program} not found: run `pio run -e display-sim` first")

    # bf_a: the plugin; bf_su 0: no start-up fill, so the run starts at rest; sbt: the standby timeout in ms.
    section("Plugin on")
    with Machine(args, {"bf_a": "1", "bf_su": "0"}) as machine:
        plugin_on(machine)
    section("Plugin on, standby timeout 15 s, in steam mode")
    with Machine(args, {"bf_a": "1", "bf_su": "0", "sbt": "15000"}) as machine:
        timeout(machine)
    section("Plugin on, refill time 60 s")
    with Machine(args, {"bf_a": "1", "bf_su": "0", "bf_st": "60000"}) as machine:
        long_time(machine)
    section("Plugin on, refill time -1 s")
    with Machine(args, {"bf_a": "1", "bf_su": "0", "bf_st": "-1000"}) as machine:
        negative_time(machine)
    section("Plugin off")
    with Machine(args, {}) as machine:
        plugin_off(machine)

    print(f"\n{sim.checks - len(sim.failures)} of {sim.checks} checks passed")
    for failure in sim.failures:
        print("FAILED:", failure)
    return 1 if sim.failures else 0


if __name__ == "__main__":
    sys.exit(main())
