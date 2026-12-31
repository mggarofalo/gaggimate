#!/usr/bin/env python3
"""End-to-end check of the late join (openspec/specs/wifi-rejoin) against the desktop simulator.

Starts the simulator so that its first two joins get no address: the display boots into setup access-point mode
with credentials stored. Then checks that it holds its attempts while a client is on the access point, tries
again when the client leaves, leaves setup mode when a join succeeds, and admits exactly the same requests on
both sides of that change. A second run without credentials checks that no join is ever started.

The simulator has no radio. This shows the display's own logic and what the web server answers; that the real
station joins, and what happens to the real access point, only the hardware shows.

    pio run -e display-sim
    scripts/wifi_rejoin_simtest.py [--port 8098]

Takes about three minutes: the 10 s join window and the 30 s between attempts are the real ones.
Python standard library only. Exits 0 when every check passes.
"""

import argparse
import json
import os
import pathlib
import shutil
import socket
import sys
import tempfile
import time

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import client_auth_simtest as sim  # noqa: E402  the simulator harness and the client side of pairing
from client_auth_simtest import check, section  # noqa: E402

RETRY_S = 30
STA, AP_STA = 1, 3


def wifi(device):
    return json.loads(device.console("wifi state"))


def wait_for(predicate, seconds):
    deadline = time.time() + seconds
    while time.time() < deadline:
        if predicate():
            return True
        time.sleep(0.25)
    return predicate()


def scan(device, client):
    """Asks for a network scan over a signed WebSocket; returns the reply's error, or None when it was accepted."""
    status, sock = device.websocket("/ws?gm=" + client.token("GET", "/ws"))
    if status != 101:
        return f"upgrade {status}"
    try:
        sock.send(json.dumps({"tp": "req:wifi:scan", "rid": "scan-1"}))
        deadline = time.time() + 5
        while time.time() < deadline:
            sock.sock.settimeout(max(0.05, deadline - time.time()))
            try:
                opcode, payload = sock.read()
            except (socket.timeout, OSError):
                break
            if opcode == 1:
                message = json.loads(payload)
                if message.get("tp") == "res:wifi:scan":
                    return None if message.get("success") else message.get("error")
        return "no answer"
    finally:
        sock.close()


def status_frame(device, client):
    """The display's addresses as the web UI is told them: the slow evt:status message on a signed WebSocket.
    A new socket is first sent the last such message the display built, which may predate a change, and a fresh
    one within a status period; so this listens for 3 s and returns the last one."""
    status, sock = device.websocket("/ws?gm=" + client.token("GET", "/ws"))
    if status != 101:
        return {"upgrade": status}
    frame = {}
    try:
        deadline = time.time() + 3
        while time.time() < deadline:
            sock.sock.settimeout(max(0.05, deadline - time.time()))
            try:
                opcode, payload = sock.read()
            except (socket.timeout, OSError):
                break
            if opcode == 1:
                message = json.loads(payload)
                if message.get("tp") == "evt:status" and "dap" in message:
                    frame = message
        return frame
    finally:
        sock.close()


def admitted(device, client, where):
    """The requests the pairing and origin checks decide, with pairing required. Same outcome in both modes."""
    status, body = device.request("GET", "/api/settings")
    check((status, body) == (401, b"unpaired"), f"{where}: unsigned GET /api/settings is refused", (status, body))
    status, body = device.request("POST", "/api/settings", sim.FORM, "wifiSsid=x")
    check((status, body) == (401, b"unpaired"), f"{where}: unsigned POST /api/settings is refused", (status, body))
    status, sock = device.websocket("/ws")
    check(status == 401, f"{where}: unsigned WebSocket upgrade is refused", status)
    if sock:
        sock.close()
    check(client.request("GET", "/api/settings")[0] == 200, f"{where}: the paired client's signed request is handled")
    status = client.request("GET", "/api/status", headers={"Origin": "http://evil.example"})[0]
    check(status == 403, f"{where}: a request from another site's page is refused, signed or not", status)
    check(device.request("GET", "/")[0] == 200, f"{where}: the web UI's files are served")


def late_join(device):
    section("Boot: two joins get no address, credentials are stored")
    os.environ["GAGGIMATE_SIM_WIFI_MISSES"] = "2"
    device.start()
    armed = time.time()  # the server answers right after the join window ends
    del os.environ["GAGGIMATE_SIM_WIFI_MISSES"]
    state = wifi(device)
    check(state == {"mode": AP_STA, "connected": False, "begins": 1}, "the display is in setup mode after one join", state)
    settings = json.loads(device.request("GET", "/api/settings")[1])
    check(settings.get("apMode") is True and settings.get("deviceIp") == "4.4.4.1", "settings report setup mode",
          {k: settings.get(k) for k in ("apMode", "deviceIp")})
    boot = device.auth()["boot"]

    client, _ = sim.pair(device, "Setup phone")
    check(device.pairing("require on") == "ok", "pairing is required from here on")
    admitted(device, client, "setup mode")
    check(scan(device, client) is None, "setup mode: the wizard's network scan is accepted")
    frame = status_frame(device, client)
    check(frame.get("dap") == "4.4.4.1" and frame.get("dip") == "",
          "setup mode: the status reports the access point's address", (frame.get("dap"), frame.get("dip")))

    section("A client on the access point holds the attempts off")
    device.console("wifi clients 1")
    time.sleep(max(0, armed + RETRY_S + 8 - time.time()))
    state = wifi(device)
    check(state["begins"] == 1 and state["mode"] == AP_STA, f"no join was started in {RETRY_S + 8} s", state)
    device.console("wifi clients 0")
    check(wait_for(lambda: wifi(device)["begins"] == 2, 3), "the client leaves: a join starts at once", wifi(device))
    second = time.time()
    state = wifi(device)
    check(state["mode"] == AP_STA and not state["connected"], "that join got no address: still setup mode", state)
    check(client.request("GET", "/api/settings")[0] == 200, "and the access point's web server still answers")

    section("The next join gets an address")
    time.sleep(max(0, second + RETRY_S - 3 - time.time()))
    check(wifi(device)["begins"] == 2, "no join before 30 s have passed", wifi(device))
    check(wait_for(lambda: wifi(device)["begins"] == 3, 8), "a join starts 30 s after the last", wifi(device))
    check(wait_for(lambda: wifi(device) == {"mode": STA, "connected": True, "begins": 3}, 3),
          "the display is in station mode, connected: the access point is off", wifi(device))
    status, body = client.request("GET", "/api/settings")
    settings = json.loads(body) if status == 200 else {}
    check(settings.get("apMode") is False and settings.get("deviceIp") == "192.168.1.123",
          "settings report the home network and the station's address", (status, settings.get("apMode"), settings.get("deviceIp")))
    frame = status_frame(device, client)
    check(frame.get("dap") == "" and frame.get("dip") == "192.168.1.123",
          "the status reports the station's address and no access-point address", (frame.get("dap"), frame.get("dip")))
    log = device.log()
    check("Stopped catchall DNS" in log, "the captive-portal DNS was stopped")
    check(log.count("Started webserver") == 1, "the web server was not restarted")

    section("The same requests are admitted after the join")
    check(device.auth()["boot"] == boot, "the per-boot value is unchanged")
    admitted(device, client, "home network")  # the client still signs with the boot value it fetched in setup mode
    check(scan(device, client) == "notAp", "home network: the wizard's network scan is refused", scan(device, client))

    section("No further joins once it has joined")
    time.sleep(RETRY_S + 5)
    state = wifi(device)
    check(state == {"mode": STA, "connected": True, "begins": 3}, f"no join was started in the next {RETRY_S + 5} s", state)
    device.stop()


def no_credentials(device):
    section("No credentials: setup mode, and no join is ever started")
    device.start("--ap")
    state = wifi(device)
    check(state == {"mode": AP_STA, "connected": False, "begins": 0}, "the display is in setup mode without a join", state)
    time.sleep(RETRY_S + 5)
    state = wifi(device)
    check(state == {"mode": AP_STA, "connected": False, "begins": 0}, f"no join was started in {RETRY_S + 5} s", state)
    device.stop()


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--program", default=sim.ROOT / ".pio" / "build" / "display-sim" / "program", type=pathlib.Path)
    parser.add_argument("--port", default=8098, type=int)
    args = parser.parse_args()
    if not args.program.exists():
        raise SystemExit(f"{args.program} not found: run `pio run -e display-sim` first")

    for scenario, prefix in ((late_join, "gm-wifi-rejoin-"), (no_credentials, "gm-wifi-rejoin-ap-")):
        workdir = pathlib.Path(tempfile.mkdtemp(prefix=prefix))
        (workdir / "sim_data" / "nvs").mkdir(parents=True)
        (workdir / "sim_data" / "nvs" / "controller.json").write_text(json.dumps({"setup_ok": "1"}))
        device = sim.Device(args.program.resolve(), args.port, workdir)
        try:
            scenario(device)
        finally:
            device.stop()
            shutil.rmtree(workdir, ignore_errors=True)

    print(f"\n{sim.checks - len(sim.failures)} of {sim.checks} checks passed")
    for failure in sim.failures:
        print("FAILED:", failure)
    return 1 if sim.failures else 0


if __name__ == "__main__":
    sys.exit(main())
