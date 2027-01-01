#!/usr/bin/env python3
"""End-to-end check of the uncommanded-heat alarm against the desktop simulator (openspec/specs/uncommanded-heat).

Starts the simulator with a fresh data folder and its console (sim/README.md). `controller heat on` makes the mock
boiler heat by 1 °C a second while its reports say the heater is off, as the machine did on 2027-01-01. Checks that
the alarm is raised within 25 s, what the status frames and the flight record
then hold, that the display commands no heat and refuses to leave standby, that the alarm is stored (also when the
first write fails) and survives a restart, that beside a controller that sends no diagnostics it can be acknowledged
after two minutes and is marked as not checked, that otherwise it cannot be acknowledged until the boiler has been at
rest for two minutes, that the touch screen and the web socket can both acknowledge it, that heating is then commanded again and
raises no alarm, and that the controller's own trip shows its own words.

    pio run -e display-sim
    scripts/uncommanded_heat_simtest.py [--port 8096] [--shots DIR]

Python standard library only. Exits 0 when every check passes. It takes about fourteen minutes: the rule needs
a minute of history, an acknowledgement needs two minutes of a boiler at rest (twice), and commanded heat takes a
minute and a half to leave the rule's history. The rule itself is covered by
test/test_uncommanded_heat, against the machine's own records.
"""

import argparse
import json
import pathlib
import shutil
import socket
import sys
import tempfile
import time

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import client_auth_simtest as sim  # noqa: E402  (the simulator, a paired client and the WebSocket reader)

check, section = sim.check, sim.section

OFFSET = 8
ALARM = 100  # uncommanded_heat::ERROR_CODE
TITLE = "Heater is not obeying"
ACKNOWLEDGE = "240 350"  # the panel's button, as BoilerFaultOverlay.cpp lays it out on 480x480
ROUTE = "/api/flight-records"


class Status:
    """The status as a browser keeps it: fast and slow frames merged."""

    def __init__(self, device):
        status, self.ws = device.websocket("/ws")
        check(status == 101, "the socket opens", status)
        self.state = {}
        self.answers = {}

    def read(self, seconds):
        """Merges the frames of the next `seconds`; returns the fast frames among them."""
        fast, deadline = [], time.time() + seconds
        while time.time() < deadline:
            self.ws.sock.settimeout(max(0.05, deadline - time.time()))
            try:
                opcode, payload = self.ws.read()
            except socket.timeout:
                break
            if opcode != 1:
                continue
            frame = json.loads(payload)
            if frame.get("tp") == "evt:status":
                if "ct" in frame:  # a fast frame carries `uh` only while the alarm is up
                    self.state.pop("uh", None)
                    fast.append(frame)
                self.state.update(frame)
            elif "rid" in frame:
                self.answers[frame["rid"]] = frame
        return fast

    def until(self, test, seconds):
        """Reads until `test(state)` holds; returns how long that took, or None."""
        start = time.time()
        while time.time() - start < seconds:
            self.read(0.3)
            if test(self.state):
                return time.time() - start
        return None

    def request(self, message, rid):
        self.ws.send(json.dumps(dict(message, rid=rid)))
        self.until(lambda _: rid in self.answers, 3)
        return self.answers.get(rid)

    def close(self):
        self.ws.close()


def alarm_up(state):
    return state.get("sys", {}).get("c") == ALARM


def stored(device):
    path = device.workdir / "sim_data" / "nvs" / "gm_heat.json"
    return (json.loads(path.read_text()) or {}).get("latched") if path.exists() else None


def records(device):
    status, body = device.request("GET", ROUTE)
    return [int(line.split(",")[0]) for line in body.decode().split()] if status == 200 else None


def shot(device, shots, name):
    if shots is None:
        return
    shots.mkdir(parents=True, exist_ok=True)
    device.console("wait 400")
    path = shots / f"{name}.bmp"
    device.console(f"shot {path}")
    sim.to_png(path)


def telemetry(device, status):
    section("Inputs in the status frame")
    status.read(1.5)
    io = status.state.get("io")
    check(io == {"bs": None, "ss": None, "v": 0}, "io: both switches unknown until they move, valve not commanded", io)
    check("uh" not in status.state, "no uh while there is no alarm")
    check(status.state.get("sys", {}).get("c") == 0 and status.state["sys"].get("t") == "" and
          status.state["sys"].get("d") == "", "no error, no fault's words", status.state.get("sys"))
    device.console("controller steam-switch on")
    status.read(1.0)
    check(status.state["io"]["ss"] == 1 and status.state["io"]["bs"] is None, "the steam switch shows on", status.state["io"])
    device.console("controller steam-switch off")
    status.read(1.0)
    check(status.state["io"]["ss"] == 0, "and off", status.state["io"])
    status.ws.send(json.dumps({"tp": "req:change-mode", "mode": 0}))
    status.read(0.6)


def normal_heating(device, status):
    section("Heating is commanded again, and normal heating raises no alarm")
    status.ws.send(json.dumps({"tp": "req:change-mode", "mode": 1}))
    status.read(2.0)
    check(status.state.get("m") == 1 and status.state.get("bd", {}).get("sp", 0) > 90,
          "brew mode: the controller is sent a setpoint again", (status.state.get("m"), status.state.get("bd")))
    start = status.state["ct"]
    status.read(40.0)
    check(status.state["ct"] > start + 20, "the boiler heated", (start, status.state["ct"]))
    check(not alarm_up(status.state) and status.state["sys"]["s"] == "ready" and not device.ui()["topLayer"],
          "no alarm and no panel", status.state.get("sys"))
    status.ws.send(json.dumps({"tp": "req:change-mode", "mode": 0}))
    status.read(1.0)
    check(status.state.get("m") == 0, "back in standby", status.state.get("m"))
    # The rule allows for heat commanded in the last 65 s, so let that leave its history.
    status.read(95.0)
    check(not alarm_up(status.state), "and cooling raises none either", status.state.get("sys"))


def the_alarm(device, status, shots, started):
    section("The heater heats with nothing commanded")
    # The rule can find nothing in its first minute: the seconds before the first report count as heater on.
    status.read(max(0.0, 62.0 - (time.time() - started)))
    check(not alarm_up(status.state), "a boiler at rest raises no alarm", status.state.get("sys"))
    before = records(device)
    device.console("nvs fail on")  # the first write of the alarm fails
    device.console("controller heat on")
    took = status.until(alarm_up, 30)
    check(took is not None and took <= 25, "the alarm is raised within 25 s", took)
    status.read(1.0)
    sys_ = status.state["sys"]
    check(sys_["s"] == "error" and sys_["c"] == ALARM and sys_["m"] == TITLE and sys_["t"] == TITLE,
          "system state: error 100 with its title", sys_)
    check("commanded off" in sys_["d"] and "steam switch off" in sys_["d"] and "Do not restart" in sys_["d"],
          "and what to do", sys_["d"])
    check(status.state.get("uh") == {"ack": 0, "w": 0, "u": 0}, "uh: up, not acknowledgeable, no countdown while it heats",
          status.state.get("uh"))
    check(status.state["m"] == 0 and status.state["bd"]["sp"] == 0 and status.state["bd"]["on"] == 0,
          "standby, no setpoint, and the controller's reports still say the heater is off", status.state["bd"])
    check(device.ui()["topLayer"] == 1, "the touch screen shows the panel", device.ui())
    shot(device, shots, "1-alarm-heating")

    listed = records(device)
    check(listed is not None and len(listed) == len(before) + 1, "a flight record was started", (before, listed))
    if listed:
        time.sleep(1.5)
        text = device.request("GET", f"{ROUTE}?id={listed[-1]}")[1].decode()
        lines = text.splitlines()
        check(lines[0] == "# gaggimate flight record v1" and f" error={ALARM} " in lines[1], "the format line, error 100", lines[:2])
        rows = [line.split(",") for line in lines if line[:1].isdigit()]
        check(rows[0][16] == "0" and rows[-1][16] == "1", "its alarm column turns from 0 to 1", (rows[0], rows[-1]))
        check(rows[-1][15] == "0" and rows[-1][14] == "" and rows[-1][13] == "0",
              "with the steam switch (off), the brew switch (unknown) and the valve command", rows[-1])
        check(rows[-1][8] == "0.00", "and the heater command at 0 throughout the rise", rows[-1])

    section("No heat is commanded while the alarm is up")
    status.ws.send(json.dumps({"tp": "req:change-mode", "mode": 1}))
    status.read(1.5)
    check(status.state["m"] == 0 and status.state["bd"]["sp"] == 0, "a mode change is refused: standby, no setpoint",
          (status.state["m"], status.state["bd"]["sp"]))
    status.ws.send(json.dumps({"tp": "req:process:activate"}))
    status.read(1.0)
    check(not (status.state.get("process") or {}).get("a"), "no process starts", status.state.get("process"))
    answer = status.request({"tp": "req:boiler-fault:ack"}, "ack-1")
    check(answer == {"tp": "res:boiler-fault:ack", "rid": "ack-1", "success": False, "reason": "notAtRest"},
          "the web socket's acknowledgement is refused while the boiler heats", answer)
    device.console("tap " + ACKNOWLEDGE)
    device.console("wait 300")
    device.console("tap " + ACKNOWLEDGE)
    status.read(1.0)
    check(alarm_up(status.state), "and so are taps on the panel's button")

    section("The alarm is stored, also when the first write fails")
    check(stored(device) != "1", "not stored while storage fails", stored(device))
    device.console("nvs fail off")
    time.sleep(6.5)  # a failed write is tried again after 5 s
    check(stored(device) == "1", "stored once storage works", stored(device))
    device.console("controller heat off")


def restart(device, status, shots):
    section("A restart does not clear it")
    before = records(device)
    status.close()
    device.stop()
    device.start()  # the mock sends no diagnostics until told to: a controller that says nothing of the boiler
    status = Status(device)
    took = status.until(alarm_up, 10)
    check(took is not None, "the alarm is up after the restart", status.state.get("sys"))
    status.read(1.0)
    check(status.state.get("m") == 0 and status.state.get("uh") == {"ack": 0, "w": 0, "u": 0},
          "standby, not acknowledgeable", (status.state.get("m"), status.state.get("uh")))
    check(device.ui()["topLayer"] == 1, "the panel is back")
    check(records(device) == before, "and no second record is written for it", (before, records(device)))
    answer = status.request({"tp": "req:boiler-fault:ack"}, "ack-2")
    check(answer and answer["success"] is False and answer["reason"] == "notAtRest",
          "an acknowledgement straight after the restart is refused: nothing is known of the boiler yet", answer)

    section("A boiler the display cannot check")
    took = status.until(lambda state: (state.get("uh") or {}).get("u") == 1, 130)
    check(took is not None and took >= 100, "after two minutes without a reading, and not before", took)
    check(status.state.get("uh") == {"ack": 1, "w": 0, "u": 1}, "the alarm can be acknowledged, marked as not checked",
          status.state.get("uh"))
    shot(device, shots, "1b-alarm-unread")
    device.console("tap " + ACKNOWLEDGE)
    status.read(0.8)
    check(alarm_up(status.state), "one tap only arms the button")
    shot(device, shots, "1c-alarm-unread-confirm")  # the panel still says that the boiler cannot be checked
    device.console("wait 5000")  # the armed button goes back by itself
    status.read(0.5)
    device.console("controller diagnostics on")
    took = status.until(lambda state: state.get("uh") == {"ack": 0, "w": 0, "u": 0}, 5)
    check(took is not None, "the first reading ends it: the boiler is checked again", status.state.get("uh"))
    return status


def wait_for_rest(status, what):
    """Until the alarm can be acknowledged; checks that the wait was counted down."""
    seen = []

    def ready(state):
        uh = state.get("uh") or {}
        if uh.get("w"):
            seen.append(uh["w"])
        return uh.get("ack") == 1

    took = status.until(ready, 200)
    check(took is not None, what, status.state.get("uh"))
    check(len(seen) > 20 and max(seen) >= 115 and seen == sorted(seen, reverse=True) and min(seen) <= 3,
          "the wait counts down from two minutes", (seen[:3], seen[-3:]))
    return took


def acknowledge_on_the_screen(device, status, shots):
    section("Acknowledged on the touch screen")
    shot(device, shots, "2-alarm-checking")
    took = wait_for_rest(status, "with the boiler at rest the alarm becomes acknowledgeable")
    check(took is None or took >= 110, "not before two minutes at rest", took)
    shot(device, shots, "3-alarm-ready")
    device.console("tap " + ACKNOWLEDGE)
    status.read(0.8)
    check(alarm_up(status.state), "one tap only arms the button")
    shot(device, shots, "4-alarm-confirm")
    device.console("wait 5000")  # the armed button goes back by itself
    status.read(0.5)
    device.console("tap " + ACKNOWLEDGE)
    status.read(0.8)
    check(alarm_up(status.state), "a second tap long after the first arms it again")
    device.console("wait 300")
    device.console("tap " + ACKNOWLEDGE)
    took = status.until(lambda state: not alarm_up(state), 5)
    check(took is not None, "two taps acknowledge it")
    status.read(1.0)
    check(status.state["sys"] == {"s": "ready", "m": "", "c": 0, "t": "", "d": ""} and "uh" not in status.state,
          "system state ready, no uh", status.state.get("sys"))
    check(device.ui()["topLayer"] == 0, "the panel is gone")
    time.sleep(1.0)
    check(stored(device) == "0", "and storage says so", stored(device))


def again_and_the_trip(device, status, shots):
    section("Raised again, then the controller trips")
    device.console("controller heat on")
    # The mock boiler cools by most of a degree a second, many times faster than a real one, and a rise is measured
    # from the hottest reading of the last 90 s: the boiler first has to pass where it was a minute and a half ago.
    took = status.until(alarm_up, 75)
    check(took is not None, "the heater disobeys again: the alarm is raised again", took)
    device.console("controller heat off")
    device.console("controller error 4")
    status.read(2.0)
    sys_ = status.state["sys"]
    check(sys_["c"] == ALARM and sys_["m"] == TITLE, "with the controller tripped as well, the alarm's words stay", sys_)
    check(status.state["bd"]["f"] == 4 and status.state["bd"]["tr"] == 1, "while the diagnostics show the trip", status.state["bd"])
    wait_for_rest(status, "the alarm becomes acknowledgeable with the controller still tripped")

    section("Acknowledged over the web socket")
    answer = status.request({"tp": "req:boiler-fault:ack"}, "ack-3")
    check(answer == {"tp": "res:boiler-fault:ack", "rid": "ack-3", "success": True}, "the acknowledgement is accepted", answer)
    status.read(1.5)
    sys_ = status.state["sys"]
    check(sys_["s"] == "error" and sys_["c"] == 4 and sys_["m"] == "Boiler over temperature",
          "what is left is the controller's trip, with its own title", sys_)
    check("Do not restart" in sys_["d"] and "steam switch off" in sys_["d"] and "restart..." not in sys_["m"],
          "whose words do not tell the owner to restart and retry", sys_["d"])
    check("uh" not in status.state and device.ui()["topLayer"] == 1, "no uh; the panel shows the trip", status.state.get("uh"))
    shot(device, shots, "5-trip")
    device.console("tap " + ACKNOWLEDGE)
    device.console("wait 300")
    device.console("tap " + ACKNOWLEDGE)
    status.read(1.0)
    check(status.state["sys"]["c"] == 4, "a trip has nothing to acknowledge: it ends when the machine is restarted")
    answer = status.request({"tp": "req:boiler-fault:ack"}, "ack-4")
    check(answer and answer["success"] is False and answer["reason"] == "notLatched", "and the web socket says so", answer)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--program", default=sim.ROOT / ".pio" / "build" / "display-sim" / "program", type=pathlib.Path)
    parser.add_argument("--port", default=8096, type=int)
    parser.add_argument("--shots", type=pathlib.Path, help="folder for screenshots of the panel")
    args = parser.parse_args()
    if not args.program.exists():
        raise SystemExit(f"{args.program} not found: run `pio run -e display-sim` first")

    # The checks would otherwise run against whatever already answers there, such as another checkout's simulator.
    try:
        socket.create_connection(("127.0.0.1", args.port), timeout=1).close()
        raise SystemExit(f"port {args.port} is already in use: pass another with --port")
    except OSError:
        pass

    workdir = pathlib.Path(tempfile.mkdtemp(prefix="gm-uncommanded-heat-"))
    (workdir / "sim_data" / "nvs").mkdir(parents=True)
    (workdir / "sim_data" / "nvs" / "controller.json").write_text(json.dumps({"setup_ok": "1", "to": str(OFFSET)}))
    device = sim.Device(args.program.resolve(), args.port, workdir)
    shots = args.shots.resolve() if args.shots else None
    try:
        device.start()
        started = time.time()
        device.console("controller diagnostics on")
        status = Status(device)
        telemetry(device, status)
        the_alarm(device, status, shots, started)
        status = restart(device, status, shots)
        acknowledge_on_the_screen(device, status, shots)
        normal_heating(device, status)
        again_and_the_trip(device, status, shots)
        status.close()
    finally:
        device.stop()
        shutil.rmtree(workdir, ignore_errors=True)

    print(f"\n{sim.checks - len(sim.failures)} of {sim.checks} checks passed")
    for failure in sim.failures:
        print("FAILED:", failure)
    return 1 if sim.failures else 0


if __name__ == "__main__":
    sys.exit(main())
