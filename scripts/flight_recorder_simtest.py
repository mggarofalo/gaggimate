#!/usr/bin/env python3
"""End-to-end check of boiler diagnostics on the web socket, the steam cap and the flight recorder, against the
desktop simulator.

Starts the simulator with a fresh data folder and its console (sim/README.md). The mock controller sends diagnostics
and raises errors on console commands, as the fork's controller firmware would. Checks the `bd` object in the fast
status frame with and without diagnostics, the capped steam target and the setpoint the controller is sent, that a
record appears after error 4 and only then, its content, that it is refused without pairing when pairing is required,
that old records are deleted, that a trip only the diagnostics show becomes error 4 and writes one record, and that
a file holding no record is neither listed nor allowed to push a record out. The specs are openspec/specs/boiler-telemetry, flight-recorder and
boiler-temperature-limits.

    pio run -e display-sim
    scripts/flight_recorder_simtest.py [--port 8098]

Python standard library only. Exits 0 when every check passes. The size bounds of a record (how long it grows, 96 KiB)
are covered by test/test_flight_recorder, not here.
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
STORED_STEAM_TARGET = 155
STEAM_CAP = 145
COLUMNS = ("t_ms,mode,temp,target,pressure,heater_power,raw_temp,setpoint,heater_on,faults,trip_reason,peak,"
           "pump_power,valve_cmd,brew_sw,steam_sw,alarm")
ROUTE = "/api/flight-records"


def fast_frames(ws, seconds):
    """The fast status frames (those with a temperature) that arrive within `seconds`."""
    frames, deadline = [], time.time() + seconds
    while time.time() < deadline:
        ws.sock.settimeout(max(0.05, deadline - time.time()))
        try:
            opcode, payload = ws.read()
        except socket.timeout:
            break
        if opcode != 1:
            continue
        frame = json.loads(payload)
        if frame.get("tp") == "evt:status" and "ct" in frame:
            frames.append(frame)
    return frames


def stored_settings(device):
    return json.loads((device.workdir / "sim_data" / "nvs" / "controller.json").read_text())


def records(device):
    status, body = device.request("GET", ROUTE)
    lines = body.decode().split()
    return status, [tuple(int(part) for part in line.split(",")) for line in lines]


def rows_of(text):
    return [line.split(",") for line in text.splitlines() if line[:1].isdigit()]


def diagnostics_on_the_socket(device):
    section("Diagnostics on the web socket")
    status, ws = device.websocket("/ws")
    check(status == 101, "the socket opens", status)

    frames = fast_frames(ws, 1.6)
    check(len(frames) >= 2, "fast frames arrive", len(frames))
    check(all("bd" not in frame for frame in frames), "no bd from a controller that sends no diagnostics")

    device.console("controller diagnostics on")
    frames = fast_frames(ws, 1.6)
    with_bd = [frame for frame in frames if "bd" in frame]
    check(len(with_bd) >= 2, "bd appears when the controller sends diagnostics", frames[-1:] if frames else "no frames")
    if with_bd:
        frame = with_bd[-1]
        bd = frame["bd"]
        check(sorted(bd) == ["f", "on", "pk", "rt", "sp", "tr"], "bd has exactly rt, sp, on, f, tr, pk", bd)
        check(abs(bd["rt"] - (frame["ct"] + OFFSET)) < 1.0, "rt is raw: the displayed temperature plus the offset",
              (bd["rt"], frame["ct"]))
        check(bd["f"] == 0 and bd["tr"] == 0 and bd["pk"] == 0, "no faults, no trip, no peak", bd)
        check(0 <= bd["on"] <= 1, "on is a fraction", bd["on"])
        check(bd["sp"] == 0, "no setpoint in standby", bd["sp"])
    return ws


def steam_cap(device, ws):
    section("Steam cap")
    check(stored_settings(device).get("ts") == str(STORED_STEAM_TARGET), "the stored steam target is above the cap",
          stored_settings(device).get("ts"))
    ws.send(json.dumps({"tp": "req:change-mode", "mode": 2}))
    frames = [frame for frame in fast_frames(ws, 2.1) if "bd" in frame]
    check(bool(frames), "frames after selecting steam")
    if frames:
        frame = frames[-1]
        check(frame["tt"] == STEAM_CAP, "the steam target in use is the cap", frame["tt"])
        check(frame["bd"]["sp"] == STEAM_CAP + OFFSET, "the controller is sent the cap plus the offset, raw in bd.sp",
              frame["bd"]["sp"])
    status, body = device.request("GET", "/api/settings")
    check(status == 200 and json.loads(body).get("targetSteamTemp") == STEAM_CAP, "settings report the capped target",
          (status, body[:80]))
    ws.send(json.dumps({"tp": "req:raise-temp"}))
    frames = fast_frames(ws, 1.1)
    check(bool(frames) and frames[-1]["tt"] == STEAM_CAP, "raising at the cap changes nothing",
          frames[-1]["tt"] if frames else None)
    time.sleep(2.5)  # the simulator writes changed settings every 2 s
    check(stored_settings(device).get("ts") == str(STORED_STEAM_TARGET), "the stored steam target was not rewritten",
          stored_settings(device).get("ts"))

    device.console("controller diagnostics off")
    frames = fast_frames(ws, 1.6)
    check(bool(frames) and "bd" not in frames[-1], "bd goes when the controller stops sending diagnostics")
    device.console("controller diagnostics on")


def a_record_after_a_thermal_error(device):
    section("Flight recorder")
    status, listed = records(device)
    check(status == 200 and listed == [], "no records to begin with", (status, listed))

    device.console("controller error 2")
    time.sleep(1.5)
    check(records(device)[1] == [], "another error writes no record", records(device)[1])

    tripped = time.time()
    device.console("controller error 4")
    listed = []
    while time.time() - tripped < 3 and not listed:
        time.sleep(0.05)
        listed = records(device)[1]
    check(len(listed) == 1 and listed[0][0] == 1, "error 4 writes record 1", listed)
    check(time.time() - tripped < 1.5, "the record is there within about a second", round(time.time() - tripped, 2))

    status, body = device.request("GET", ROUTE + "?id=1")
    text = body.decode()
    lines = text.splitlines()
    check(status == 200, "the record can be fetched", status)
    check(lines[:1] == ["# gaggimate flight record v1"], "it starts with the format line", lines[:1])
    check(len(lines) > 1 and f"id=1 error=4 trip_ms=" in lines[1] and f"offset={OFFSET} " in lines[1],
          "the header names the record, the error and the offset", lines[1:2])
    check(COLUMNS in lines, "the column names are there")
    first = rows_of(text)
    check(len(first) > 20, "the reports from before the trip are in it", len(first))
    check(all(len(row) == 17 for row in first), "every row has seventeen columns")
    times = [int(row[0]) for row in first]
    check(times == sorted(times), "rows are oldest first")
    check(any(row[6] == "" for row in first) and any(row[6] != "" for row in first),
          "rows from before and after diagnostics were switched on differ in the six diagnostics columns")
    check(any(row[1] == "2" and row[3] == f"{STEAM_CAP}.0" and row[7] == f"{STEAM_CAP + OFFSET}.0" for row in first),
          "the steam rows show the displayed target and the raw setpoint")

    time.sleep(2.2)
    later = rows_of(device.request("GET", ROUTE + "?id=1")[1].decode())
    check(len(later) > len(first) + 5, "reports after the trip are appended", (len(first), len(later)))
    check(later[-1][9] == "4" and later[-1][10] == "1" and float(later[-1][11]) > 0,
          "they carry the trip: faults 4, reason 1, a peak", later[-1])
    check(later[:len(first)] == first, "what was written at the trip is unchanged")

    check(device.request("GET", ROUTE + "?id=9")[0] == 404, "an unknown record is 404")
    for bad in ("abc", "0", "1.csv", "..%2F1", ""):
        check(device.request("GET", ROUTE + "?id=" + bad)[0] == 400, f"id={bad!r} is 400")
    check(device.request("POST", ROUTE)[0] == 405, "POST is 405")
    check(device.request("DELETE", ROUTE + "?id=1")[0] == 405, "DELETE is 405")
    check(records(device)[1][0][0] == 1, "the record is still there")


def pairing(device):
    section("Records and pairing")
    client, _ = sim.pair(device, "recorder-test")
    check(device.request("GET", ROUTE + "?id=1")[0] == 200, "pairing not required: an unsigned request is served")
    check(device.console("pairing require on") == "ok", "pairing is now required")
    for target in (ROUTE, ROUTE + "?id=1"):
        status, body = device.request("GET", target)
        check(status == 401, f"unsigned GET {target} is refused", status)
        check(b"t_ms" not in body and b"flight record" not in body and b"," not in body,
              "and the refusal holds no part of a record", body[:60])
    status, body = client.request("GET", ROUTE)
    check(status == 200 and body.decode().startswith("1,"), "a paired client lists the records", (status, body[:40]))
    status, body = client.request("GET", ROUTE, "?id=1")
    check(status == 200 and body.decode().startswith("# gaggimate flight record v1"), "and fetches one",
          (status, body[:40]))
    status, ws = device.websocket("/ws")
    check(status == 401, "the socket that carries bd is refused without a token too", status)
    check(device.console("pairing require off") == "ok", "pairing is no longer required")


def retention(device):
    section("At most four records")
    for expected in (2, 3, 4, 5):
        device.stop()
        device.start()  # the error latches on the display until it restarts
        device.console("controller error 4")
        time.sleep(1.2)
        listed = [record[0] for record in records(device)[1]]
        check(listed[-1:] == [expected], f"trip after restart writes record {expected}", listed)
    device.stop()
    device.start()
    listed = [record[0] for record in records(device)[1]]
    check(listed == [2, 3, 4, 5], "the oldest record is deleted once the fifth is complete", listed)
    check(device.request("GET", ROUTE + "?id=1")[0] == 404, "record 1 is gone")
    status, body = device.request("GET", ROUTE + "?id=5")
    check(status == 200 and b"id=5 error=4" in body, "record 5 names itself", body[:80])


def controller_error(device):
    return json.loads(device.request("GET", "/api/settings")[1])["controllerError"]


def a_trip_whose_error_frame_is_lost(device):
    section("A trip the controller reports only in its diagnostics")
    device.stop()
    device.start()
    before = [record[0] for record in records(device)[1]]
    check(controller_error(device) == 0, "no error to begin with", controller_error(device))
    device.console("controller trip")  # diagnostics are off after a restart, as from stock firmware
    time.sleep(1.2)
    check(controller_error(device) == 0, "a trip no report shows changes nothing", controller_error(device))
    check([record[0] for record in records(device)[1]] == before, "and writes no record")

    device.console("controller diagnostics on")
    time.sleep(1.5)
    check(controller_error(device) == 4, "reports that show the trip make it error 4", controller_error(device))
    listed = [record[0] for record in records(device)[1]]
    check(listed[-1:] == [before[-1] + 1] and len(listed) == len(before) + 1, "and one record is written", listed)
    text = device.request("GET", f"{ROUTE}?id={listed[-1]}")[1].decode()
    rows = rows_of(text)
    check(any(row[10] == "" for row in rows) and rows[-1][10] == "1",
          "holding the reports from before the trip and those that show it", rows[-1:])
    time.sleep(1.5)
    check([record[0] for record in records(device)[1]] == listed, "further reports of the trip start no other record")


def files_that_hold_no_record(device):
    section("Files that hold no record")
    folder = device.workdir / "sim_data" / "littlefs" / "fr"
    ids = lambda: [record[0] for record in records(device)[1]]  # noqa: E731
    before = ids()
    (folder / "90.csv").write_text("")  # what a reset before the first sync leaves
    check(ids() == before, "an empty file is not listed", ids())
    check(device.request("GET", ROUTE + "?id=90")[0] == 404, "and is not served")
    device.stop()
    (folder / "91.csv").write_text("not a record\n")
    device.start()
    kept = before[-4:]  # the record that was open at the restart may have been a fifth
    check(ids() == kept, "after a restart the newest four records are all still there", ids())
    left = sorted(path.name for path in folder.iterdir())
    check(left == [f"{record}.csv" for record in kept], "and the files that held none are deleted", left)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--program", default=sim.ROOT / ".pio" / "build" / "display-sim" / "program", type=pathlib.Path)
    parser.add_argument("--port", default=8098, type=int)
    args = parser.parse_args()
    if not args.program.exists():
        raise SystemExit(f"{args.program} not found: run `pio run -e display-sim` first")

    workdir = pathlib.Path(tempfile.mkdtemp(prefix="gm-flight-recorder-"))
    # A finished setup wizard, the machine's offset, and a steam target stored before the cap existed.
    (workdir / "sim_data" / "nvs").mkdir(parents=True)
    (workdir / "sim_data" / "nvs" / "controller.json").write_text(
        json.dumps({"setup_ok": "1", "to": str(OFFSET), "ts": str(STORED_STEAM_TARGET)}))
    device = sim.Device(args.program.resolve(), args.port, workdir)
    try:
        device.start()
        ws = diagnostics_on_the_socket(device)
        if ws:
            steam_cap(device, ws)
            ws.close()
        a_record_after_a_thermal_error(device)
        pairing(device)
        retention(device)
        a_trip_whose_error_frame_is_lost(device)
        files_that_hold_no_record(device)
    finally:
        device.stop()
        shutil.rmtree(workdir, ignore_errors=True)

    print(f"\n{sim.checks - len(sim.failures)} of {sim.checks} checks passed")
    for failure in sim.failures:
        print("FAILED:", failure)
    return 1 if sim.failures else 0


if __name__ == "__main__":
    sys.exit(main())
