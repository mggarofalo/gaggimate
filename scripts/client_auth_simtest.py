#!/usr/bin/env python3
"""End-to-end check of client pairing and signed requests against the desktop simulator.

Starts the simulator with a fresh data folder and its console (sim/README.md), then acts as a client over HTTP and
the WebSocket: existing unsigned clients with the switch off, pairing, signed requests, replays, bad MACs, a revoked
client, the switch on, a restart, and setup access-point mode. With --shots it also drives the pairing panel through
real taps and saves screenshots. The scheme is in openspec/specs/client-pairing/spec.md; this is a third
implementation of it (Python's hmac), checked first against test/client_auth_vectors.json.

    pio run -e display-sim
    scripts/client_auth_simtest.py [--port 8099] [--shots DIR]

Python standard library only. Exits 0 when every check passes.
"""

import argparse
import base64
import hashlib
import hmac
import http.client
import json
import os
import pathlib
import shutil
import socket
import subprocess
import sys
import tempfile
import time

ROOT = pathlib.Path(__file__).resolve().parent.parent
VECTORS = json.loads((ROOT / "test" / "client_auth_vectors.json").read_text(encoding="utf-8"))

checks = 0
failures = []


def check(ok, what, detail=""):
    global checks
    checks += 1
    print(f"{'ok  ' if ok else 'FAIL'} {what}{'' if ok else '  <- ' + str(detail)}", flush=True)
    if not ok:
        failures.append(what)


def section(title):
    print(f"\n== {title}", flush=True)


# ---- the client side of the scheme -----------------------------------------------------------------------------


def mac(key: bytes, text: str) -> bytes:
    return hmac.new(key, text.encode("utf-8"), hashlib.sha256).digest()


def parse_pairing(text: str):
    """'3-AAAQE-AYEAU-…' or a URL ending '#gm1.3.CODE' -> (cid, 16 code bytes)."""
    body = text.rsplit("#", 1)[-1]
    if body.startswith("gm1."):
        _, cid, code = body.split(".")
    else:
        cid, code = body.split("-", 1)
    code = code.replace("-", "").replace(" ", "").upper()
    return int(cid.strip()), base64.b32decode(code + "=" * (-len(code) % 8))


def proof(code: bytes, cid: int, cn: str, name: str) -> str:
    return mac(code, f"gm1-pair\n{cid}\n{cn}\n{name}").hex()


def derive_key(code: bytes, cid: int, cn: str) -> bytes:
    return mac(code, f"gm1-key\n{cid}\n{cn}")


def token(key: bytes, boot: str, cid: int, ctr: int, method: str, path: str) -> str:
    return f"v1.{cid}.{ctr}." + mac(key, f"gm1\n{boot}\n{cid}\n{ctr}\n{method}\n{path}").hex()


def self_check():
    section("This script against the shared vectors")
    for case in VECTORS["cases"]:
        code = bytes.fromhex(case["code_hex"])
        key = derive_key(code, case["cid"], case["cn_hex"])
        ok = (
            parse_pairing(case["typed"]) == (case["cid"], code)
            and parse_pairing(case["url"]) == (case["cid"], code)
            and proof(code, case["cid"], case["cn_hex"], case["name"]) == case["proof"]
            and key.hex() == case["key_hex"]
            and token(key, case["boot"], case["cid"], case["ctr"], case["method"], case["path"]) == case["token"]
        )
        check(ok, f"vector: {case['label']}")


class Client:
    """A paired client: signs with max(clock, last + 1) and refetches boot once after a 401, as the spec says."""

    def __init__(self, device, cid, key):
        self.device, self.cid, self.key = device, cid, key
        self.boot = device.auth()["boot"]
        self.last = 0

    def next_ctr(self):
        self.last = max(int(time.time() * 1000), self.last + 1)
        return self.last

    def token(self, method, path, ctr=None):
        return token(self.key, self.boot, self.cid, ctr or self.next_ctr(), method, path)

    def request(self, method, path, query="", headers=None, body=None):
        signed = dict(headers or {}, **{"X-GM-Auth": self.token(method, path)})
        return self.device.request(method, path + query, signed, body)


# ---- the simulator ---------------------------------------------------------------------------------------------


class SimulatorExited(Exception):
    pass


class Device:
    def __init__(self, program, port, workdir):
        self.program, self.port, self.workdir = program, port, workdir
        self.process = None

    def start(self, *flags):
        env = dict(os.environ, GAGGIMATE_SIM_PORT=str(self.port))
        self.process = subprocess.Popen(
            [str(self.program), "--console", *flags],
            cwd=self.workdir, env=env, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
            stderr=open(self.workdir / "simulator.log", "a"), text=True,
        )
        deadline = time.time() + 20
        while time.time() < deadline:
            try:
                self.auth()
                return
            except OSError:
                time.sleep(0.2)
        raise SystemExit("the simulator did not start answering on port %d" % self.port)

    def stop(self):
        if self.process and self.process.poll() is None:
            try:
                self.console("quit")
                self.process.wait(timeout=5)
            except Exception:
                self.process.kill()
        self.process = None

    def console(self, command):
        """One console command; returns the text after 'sim> '. Other lines the simulator prints are skipped."""
        self.process.stdin.write(command + "\n")
        self.process.stdin.flush()
        while True:
            line = self.process.stdout.readline()
            if not line:
                tail = (self.workdir / "simulator.log").read_text(errors="replace")[-2000:]
                raise SimulatorExited(f"the simulator exited ({self.process.wait()}) during: {command}\n{tail}")
            if line.startswith("sim> "):
                return line[5:].strip()

    def pairing(self, command="state"):
        reply = self.console("pairing " + command)
        return json.loads(reply) if reply.startswith("{") else reply

    def ui(self):
        return json.loads(self.console("ui"))

    def request(self, method, target, headers=None, body=None):
        connection = http.client.HTTPConnection("127.0.0.1", self.port, timeout=10)
        try:
            connection.request(method, target, body=body, headers=headers or {})
            response = connection.getresponse()
            return response.status, response.read()
        finally:
            connection.close()

    def auth(self):
        status, body = self.request("GET", "/api/auth")
        if status != 200:
            raise OSError(status)
        return json.loads(body)

    def websocket(self, target, headers=None):
        """Attempts an upgrade. Returns (status, socket or None); the socket is open when the status is 101."""
        sock = socket.create_connection(("127.0.0.1", self.port), timeout=10)
        lines = [
            f"GET {target} HTTP/1.1", f"Host: 127.0.0.1:{self.port}", "Upgrade: websocket", "Connection: Upgrade",
            "Sec-WebSocket-Version: 13", "Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==",
        ] + [f"{k}: {v}" for k, v in (headers or {}).items()]
        sock.sendall(("\r\n".join(lines) + "\r\n\r\n").encode())
        head = b""
        while b"\r\n\r\n" not in head:
            chunk = sock.recv(4096)
            if not chunk:
                break
            head += chunk
        status = int(head.split(b" ", 2)[1]) if head.startswith(b"HTTP/") else 0
        if status != 101:
            sock.close()
            return status, None
        return status, WebSocket(sock, head.split(b"\r\n\r\n", 1)[1])


class WebSocket:
    """An upgraded connection: enough of RFC 6455 to read what the server sends."""

    def __init__(self, sock, data):
        self.sock, self.data = sock, data  # data: bytes that arrived after the handshake

    def close(self):
        self.sock.close()

    def _need(self, count):
        while len(self.data) < count:
            chunk = self.sock.recv(65536)
            if not chunk:
                raise OSError("closed")
            self.data += chunk

    def read(self):
        """The payload of the next frame (the server does not mask)."""
        self._need(2)
        length, offset = self.data[1] & 0x7F, 2
        if length == 126:
            self._need(4)
            length, offset = int.from_bytes(self.data[2:4], "big"), 4
        elif length == 127:
            self._need(10)
            length, offset = int.from_bytes(self.data[2:10], "big"), 10
        self._need(offset + length)
        payload = self.data[offset:offset + length]
        self.data = self.data[offset + length:]
        return payload


def pair(device, name, cn=None):
    """Opens a pairing window through the console (the screen's "Pair") and redeems it. Returns a Client."""
    state = device.pairing("open")
    cid, code = parse_pairing(state["typed"])
    cn = cn or os.urandom(16).hex()
    form = f"cid={cid}&cn={cn}&name={name}&proof={proof(code, cid, cn, name)}"
    status, body = device.request("POST", "/api/pair", {"Content-Type": "application/x-www-form-urlencoded"}, form)
    if status != 200 or json.loads(body) != {"cid": cid}:
        raise SystemExit(f"pairing failed: {status} {body!r}")
    return Client(device, cid, derive_key(code, cid, cn)), form


# ---- the checks ------------------------------------------------------------------------------------------------

FORM = {"Content-Type": "application/x-www-form-urlencoded"}


def requirement_off_existing_clients(device):
    section("Requirement off: clients that know nothing about pairing")
    info = device.auth()
    check(set(info) == {"id", "api", "auth", "required", "boot"} and info["api"] == 1 and info["auth"] == 1
          and info["required"] is False and len(info["id"]) == 12 and len(info["boot"]) == 16, "GET /api/auth describes the device", info)
    before = device.pairing()["unsigned"]
    check(device.request("GET", "/")[0] == 200, "the web UI is served")
    status, body = device.request("GET", "/api/status")
    check(status == 200 and "mode" in json.loads(body), "unsigned GET /api/status is handled", status)
    check(device.request("GET", "/api/settings")[0] == 200, "unsigned GET /api/settings is handled")
    check(device.request("GET", "/api/history/recent.bin?limit=2")[0] == 200, "unsigned shot index is served")
    status, sock = device.websocket("/ws")
    check(status == 101, "unsigned WebSocket upgrade is accepted", status)
    if sock:
        frame = sock.read()
        check(frame.startswith(b"{") and b'"tp"' in frame, "the unsigned WebSocket receives status messages", frame[:60])
        sock.close()
    check(device.request("GET", "/api/status", {"Origin": "http://evil.example"})[0] == 403, "the Origin check still refuses other sites")
    after = device.pairing()["unsigned"]
    # /api/status, /api/settings, recent.bin and /ws; not /, /api/auth, or the request the Origin check refused first.
    check(after - before == 4, "4 unsigned protected requests were counted", after - before)
    status, body = device.request("GET", "/api/status", {"X-GM-Auth": "nonsense"})
    check((status, body) == (401, b"malformed"), "a token that is presented is checked even with the switch off", (status, body))


def pairing_flow(device):
    section("Pairing")
    form = "cid=1&cn=" + "00" * 16 + "&name=x&proof=" + "0" * 64
    check(device.request("POST", "/api/pair", FORM, form)[0] == 403, "no window open: POST /api/pair is refused")
    check(device.pairing()["clients"] == [], "nothing was stored")

    state = device.pairing("open")
    check(state["pairing"] and state["cid"] == 1 and 118 <= state["secondsLeft"] <= 120, "the window opens for slot 1 with 120 s", state)
    cid, code = parse_pairing(state["typed"])
    cn, name = os.urandom(16).hex(), "sim test client"
    good = proof(code, cid, cn, name)
    wrong = ("1" if good[0] == "0" else "0") + good[1:]

    def post(fields):
        return device.request("POST", "/api/pair", FORM, "&".join(f"{k}={v}" for k, v in fields.items()))

    check(post({"cid": cid, "cn": cn, "name": name, "proof": wrong})[0] == 403, "a wrong proof is refused")
    check(post({"cid": 2, "cn": cn, "name": name, "proof": proof(code, 2, cn, name)})[0] == 403, "another slot is refused")
    check(post({"cid": cid, "cn": cn.upper(), "name": name, "proof": proof(code, cid, cn.upper(), name)})[0] == 403,
          "a nonce in upper case is refused")
    check(post({"cid": cid, "cn": cn, "name": "a%0Ab", "proof": proof(code, cid, cn, "a\nb")})[0] == 403,
          "a name with a line feed is refused")
    check(device.request("GET", "/api/pair")[0] == 405, "GET /api/pair is answered 405")
    check(device.pairing()["pairing"], "the window is still open after the failures")
    status, body = post({"cid": cid, "cn": cn, "name": name.replace(" ", "+"), "proof": good})
    check(status == 200 and json.loads(body) == {"cid": 1}, "the right proof pairs", (status, body))
    state = device.pairing()
    check(state["clients"] == [{"cid": 1, "name": name}] and not state["pairing"], "the client is listed and the window is closed", state)
    check(post({"cid": cid, "cn": cn, "name": name.replace(" ", "+"), "proof": good})[0] == 403, "the same proof does not pair twice")
    return Client(device, cid, derive_key(code, cid, cn))


def signed_requests(device, client):
    section("Signed requests")
    before = device.pairing()["unsigned"]
    status, body = client.request("GET", "/api/status")
    check(status == 200 and "mode" in json.loads(body), "a signed request is handled", (status, body))
    check(client.request("GET", "/api/history/recent.bin", "?limit=2")[0] == 200, "the query string is not part of the signature")
    check(device.pairing()["unsigned"] == before, "signed requests are not counted as unsigned")

    replayed = client.token("GET", "/api/status")
    check(device.request("GET", "/api/status", {"X-GM-Auth": replayed})[0] == 200, "a fresh token is accepted")
    status, body = device.request("GET", "/api/status", {"X-GM-Auth": replayed})
    check((status, body) == (401, b"replay"), "the same token again is refused as a replay", (status, body))

    good = client.token("GET", "/api/status")
    flipped = good[:-1] + ("0" if good[-1] != "0" else "1")
    status, body = device.request("GET", "/api/status", {"X-GM-Auth": flipped})
    check((status, body) == (401, b"bad-mac"), "a wrong MAC is refused", (status, body))
    status, body = device.request("GET", "/api/settings", {"X-GM-Auth": client.token("GET", "/api/status")})
    check((status, body) == (401, b"bad-mac"), "a token signed for another path is refused", (status, body))
    status, body = device.request("POST", "/api/status", {"X-GM-Auth": client.token("GET", "/api/status")})
    check((status, body) == (401, b"bad-mac"), "a token signed for another method is refused", (status, body))
    check(device.request("GET", "/api/status", {"X-GM-Auth": good})[0] == 200, "refusals did not spend the good token")

    status, body = device.request("GET", "/api/status", {"X-GM-Auth": token(os.urandom(32), client.boot, 2, 5, "GET", "/api/status")})
    check((status, body) == (401, b"unknown-client"), "a token for an empty slot is refused", (status, body))
    forged = f"v1.{client.cid}.{2**53 - 1}." + "0" * 64
    check(device.request("GET", "/api/status", {"X-GM-Auth": forged})[1] == b"bad-mac", "a forged token with a huge counter is refused")
    check(client.request("GET", "/api/status")[0] == 200, "and it did not move the client's window")

    path = "/api/status"
    check(device.request("GET", f"{path}?gm={client.token('GET', path)}")[0] == 200, "the token is accepted as ?gm=")
    status, body = device.request("GET", f"{path}?gm={client.token('GET', path)}", {"X-GM-Auth": client.token("GET", path)})
    check((status, body) == (401, b"malformed"), "a token in both header and query is refused", (status, body))

    base = client.next_ctr() + 1000
    client.last = base + 100
    order = [base + 5, base + 1, base + 3, base + 2, base + 4]
    statuses = [device.request("GET", path, {"X-GM-Auth": client.token("GET", path, ctr)})[0] for ctr in order]
    check(statuses == [200] * 5, "counters arriving out of order are accepted", statuses)
    for ctr in range(base + 10, base + 30):
        device.request("GET", path, {"X-GM-Auth": client.token("GET", path, ctr)})
    status, body = device.request("GET", path, {"X-GM-Auth": client.token("GET", path, base)})
    check((status, body) == (401, b"replay"), "a counter older than the last 16 is refused", (status, body))

    status, sock = device.websocket("/ws?gm=" + client.token("GET", "/ws"))
    check(status == 101, "a signed WebSocket upgrade (?gm=) is accepted", status)
    if sock:
        check(sock.read().startswith(b"{"), "the signed WebSocket receives status messages")
        sock.close()
    status, sock = device.websocket("/ws", {"X-GM-Auth": client.token("GET", "/ws")})
    check(status == 101, "a signed WebSocket upgrade (header) is accepted", status)
    if sock:
        sock.close()
    stale = client.token("GET", "/ws")
    device.websocket("/ws?gm=" + stale)[1].close()
    check(device.websocket("/ws?gm=" + stale)[0] == 401, "a replayed WebSocket upgrade is refused")


def requirement_on(device, client):
    section("Requirement on")
    device.pairing("require on")
    check(device.auth()["required"] is True, "/api/auth reports required and needs no token")
    status, body = device.request("GET", "/api/status")
    check((status, body) == (401, b"unpaired"), "unsigned GET /api/status is refused", (status, body))
    status, body = device.request("POST", "/api/settings", FORM, "mdnsName=hijacked")
    check((status, body) == (401, b"unpaired"), "unsigned POST /api/settings is refused", (status, body))
    check(device.request("GET", "/api/history/index.bin")[0] == 401, "unsigned shot history file is refused")
    check(device.request("GET", "/api/core-dump")[0] == 401, "unsigned core dump is refused")
    check(device.request("GET", "/")[0] == 200, "the web UI's files are still served")
    check(device.request("GET", "/assets/nothing.js")[0] == 404, "a missing asset is a 404, not a 401")
    check(device.request("GET", "/generate_204")[0] in (200, 302), "captive-portal probes are still answered")

    status, live = device.websocket("/ws?gm=" + client.token("GET", "/ws"))
    check(status == 101, "a signed WebSocket connects")
    refused = [device.websocket("/ws")[0] for _ in range(6)]
    check(refused == [401] * 6, "six unsigned WebSocket upgrades are refused with 401", refused)
    if live:
        try:
            live.read()
            live.read()
            check(True, "the signed WebSocket was not evicted and still receives messages")
        except OSError as error:
            check(False, "the signed WebSocket was not evicted and still receives messages", error)
        live.close()

    check(client.request("GET", "/api/status")[0] == 200, "signed GET /api/status is handled")
    status, body = client.request("GET", "/api/settings")
    check(status == 200 and b"hijacked" not in body, "signed GET /api/settings is handled, and the refused POST changed nothing")

    # Bodies reach their handler before the server-wide check, so the upload asks first and the middleware second.
    image = b"\0" * 2048
    status, body = device.request("POST", "/api/profiles/image?id=x", {"Content-Type": "application/octet-stream"}, image)
    check((status, body) == (401, b"unpaired"), "unsigned profile image upload is refused", (status, body))
    status, body = client.request("POST", "/api/profiles/image", "?id=x", {"Content-Type": "application/octet-stream"}, image)
    check(status != 401, "signed upload: asked twice, the token is spent once (no replay)", (status, body))

    status, body = client.request("POST", "/api/settings", headers=FORM, body="requirePairing=0")
    check(status == 200 and device.pairing()["required"], "the settings API cannot turn the switch off", status)


def grinder_routes(device, client):
    section("Grind-by-Sync routes (enabled for this run)")
    start = json.dumps({"ID": 9})
    headers = {"Content-Type": "application/json"}
    status, body = device.request("POST", "/api/v2/scripts/execute", headers, start)
    check((status, body) == (401, b"unpaired"), "unsigned grinder start is refused while pairing is required", (status, body))
    check(client.request("POST", "/api/v2/scripts/execute", headers=headers, body=json.dumps({"ID": 0}))[0] == 200,
          "signed grinder request: asked twice, the token is spent once")
    device.pairing("require off")
    check(device.request("POST", "/api/v2/scripts/execute", headers, json.dumps({"ID": 0}))[0] == 200,
          "with the switch off the grinder's unsigned request is handled as before")
    device.pairing("require on")


def revoke_and_pair_again(device, client):
    section("Revoke, then pair again")
    device.pairing("revoke 1")
    status, body = client.request("GET", "/api/status")
    check((status, body) == (401, b"unknown-client"), "a revoked client is refused", (status, body))
    check(device.pairing()["clients"] == [], "the list is empty")
    second, _ = pair(device, "bridge")
    check(second.cid == 1, "the freed slot is used again")
    status, body = client.request("GET", "/api/status")
    check((status, body) == (401, b"bad-mac"), "the old key does not work in the reused slot", (status, body))
    low = second.token("GET", "/api/status", 1)
    check(device.request("GET", "/api/status", {"X-GM-Auth": low})[0] == 200, "the new client starts with a fresh replay window (counter 1)")
    third, _ = pair(device, "Kitchen iPad")
    check(third.cid == 2 and third.request("GET", "/api/status")[0] == 200, "a second client gets slot 2 and can sign")
    check(second.request("GET", "/api/status")[0] == 200, "the first client is unaffected")
    return second, third


def restart(device, bridge):
    section("Restart")
    old_boot = bridge.boot
    stale = bridge.token("GET", "/api/status")
    device.stop()
    device.start()
    info = device.auth()
    check(info["required"] is True, "the switch is still on after a restart")
    names = [c["name"] for c in device.pairing()["clients"]]
    check(names == ["bridge", "Kitchen iPad"], "both clients are still paired", names)
    check(info["boot"] != old_boot, "boot changed")
    status, body = device.request("GET", "/api/status", {"X-GM-Auth": stale})
    check((status, body) == (401, b"bad-mac"), "a token made before the restart is refused", (status, body))
    bridge.boot = info["boot"]
    check(bridge.request("GET", "/api/status")[0] == 200, "after fetching boot again the client signs successfully")
    check(device.pairing()["unsigned"] == 0, "the unsigned count starts again from zero")


def access_point_mode(device):
    section("Setup access-point mode")
    device.stop()
    device.start("--ap")
    check(device.auth()["required"] is True, "the switch is on")
    check(device.request("GET", "/api/settings")[0] == 200, "unsigned GET /api/settings is handled in access-point mode")
    status, sock = device.websocket("/ws")
    check(status == 101, "unsigned WebSocket upgrade is accepted in access-point mode", status)
    if sock:
        sock.close()
    device.stop()
    device.start()
    check(device.request("GET", "/api/settings")[0] == 401, "back on Wi-Fi, the same request is refused")


def back_off(device):
    section("Requirement off again")
    device.pairing("require off")
    check(device.auth()["required"] is False, "/api/auth reports not required")
    check(device.request("GET", "/api/status")[0] == 200, "unsigned requests are handled again")


def to_png(bmp: pathlib.Path):
    png = bmp.with_suffix(".png")
    if shutil.which("sips") and subprocess.run(["sips", "-s", "format", "png", str(bmp), "--out", str(png)],
                                               capture_output=True).returncode == 0:
        bmp.unlink()
        return png
    return bmp


INFO_SCREEN = 8  # SCREEN_ID_INFO_SCREEN in src/display/ui/default/eez/screens.h


def show(device, screen):
    """Asks for the info or standby screen and waits until the display has changed to it (it finishes a fade first)."""
    device.console("screen " + screen)
    deadline = time.time() + 10
    while (device.ui()["screen"] == INFO_SCREEN) != (screen == "info") and time.time() < deadline:
        device.console("wait 200")
    device.console("wait 500")


def panel(device, shots: pathlib.Path):
    """The pairing panel through the real tap path. Coordinates are those PairingOverlay.cpp lays out on 480x480."""
    section("Touch-screen panel")
    QR, PAIR, CLOSE, SWITCH, REVOKE, CANCEL = "240 320", "172 382", "308 382", "354 286", "346 102", "240 404"
    shots.mkdir(parents=True, exist_ok=True)
    saved = []

    def shot(name):
        device.console("wait 700")
        path = shots / f"{name}.bmp"
        device.console(f"shot {path}")
        saved.append(to_png(path))

    for client in device.pairing()["clients"]:
        device.pairing(f"revoke {client['cid']}")
    show(device, "info")
    ui = device.ui()
    check(ui["qrHandlers"] == 1 and ui["topLayer"] == 0, "the info screen's QR code has one tap handler", ui)
    shot("1-info-screen")
    device.console("tap " + QR)
    check(device.ui()["topLayer"] == 1, "tapping the QR code opens the panel")
    shot("2-clients-empty")

    device.console("tap " + PAIR)
    state = device.pairing()
    check(state["pairing"] and state["cid"] == 1, "tapping Pair opens a pairing window", state)
    shot("3-pairing-code")
    device.console("tap " + CANCEL)
    check(not device.pairing()["pairing"], "tapping Cancel ends the window")

    device.console("tap " + PAIR)
    state = device.pairing()
    cid, code = parse_pairing(state["typed"])
    cn = os.urandom(16).hex()
    status, _ = device.request("POST", "/api/pair", FORM, f"cid={cid}&cn={cn}&name=bridge&proof={proof(code, cid, cn, 'bridge')}")
    check(status == 200, "a client pairs while the code is on screen")
    bridge = Client(device, cid, derive_key(code, cid, cn))
    pair(device, "Kitchen iPad")
    device.request("GET", "/api/status")
    device.request("GET", "/api/status")
    shot("4-clients-listed")

    device.console("tap " + SWITCH)
    check(device.pairing()["required"], "tapping the switch requires pairing")
    check(device.request("GET", "/api/status")[0] == 401 and bridge.request("GET", "/api/status")[0] == 200,
          "and the next unsigned request is refused while the paired client is served")
    shot("5-switch-on")
    device.console("tap " + SWITCH)
    check(not device.pairing()["required"], "tapping the switch again turns it off")

    device.console("tap " + REVOKE)
    check(len(device.pairing()["clients"]) == 2, "one tap on Revoke only arms it")
    shot("6-revoke-confirm")
    device.console("tap " + REVOKE)
    names = [c["name"] for c in device.pairing()["clients"]]
    check(names == ["Kitchen iPad"], "the second tap revokes the client", names)
    check(bridge.request("GET", "/api/status")[1] == b"unknown-client", "and its next request is refused")
    device.console("tap " + REVOKE)
    device.console("wait 4600")
    device.console("tap " + REVOKE)
    check(len(device.pairing()["clients"]) == 1, "an armed Revoke that is left alone for 4 s disarms")
    device.console("wait 4600")

    device.console("tap " + PAIR)
    check(device.pairing()["pairing"], "a window is open")
    device.console("tap " + CANCEL)
    device.console("tap " + PAIR)
    show(device, "standby")
    check(device.ui()["topLayer"] == 0, "the panel closes when the display changes screen")
    check(not device.pairing()["pairing"], "and closing it ends the open pairing window")

    show(device, "info")
    check(device.ui()["qrHandlers"] == 1, "after leaving and returning, the QR code again has one tap handler")
    device.console("tap " + QR)
    check(device.ui()["topLayer"] == 1, "one tap opens one panel")
    device.console("tap " + CLOSE)
    device.console("wait 300")
    check(device.ui()["topLayer"] == 0, "tapping Close closes it")
    device.console("screen standby")
    print("screenshots:", ", ".join(str(p) for p in saved))


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--program", default=ROOT / ".pio" / "build" / "display-sim" / "program", type=pathlib.Path)
    parser.add_argument("--port", default=8099, type=int)
    parser.add_argument("--shots", type=pathlib.Path, help="also drive the pairing panel and save screenshots here")
    args = parser.parse_args()
    if not args.program.exists():
        raise SystemExit(f"{args.program} not found: run `pio run -e display-sim` first")

    self_check()
    workdir = pathlib.Path(tempfile.mkdtemp(prefix="gm-client-auth-"))
    # A finished setup wizard (otherwise the welcome screen stays up) and Grind-by-Sync on, for its routes.
    (workdir / "sim_data" / "nvs").mkdir(parents=True)
    (workdir / "sim_data" / "nvs" / "controller.json").write_text(json.dumps({"setup_ok": "1", "mk_a": "1"}))
    device = Device(args.program.resolve(), args.port, workdir)
    try:
        device.start()
        requirement_off_existing_clients(device)
        client = pairing_flow(device)
        signed_requests(device, client)
        requirement_on(device, client)
        grinder_routes(device, client)
        bridge, _ = revoke_and_pair_again(device, client)
        restart(device, bridge)
        access_point_mode(device)
        back_off(device)
        if args.shots:
            panel(device, args.shots.resolve())
    finally:
        device.stop()
        shutil.rmtree(workdir, ignore_errors=True)

    print(f"\n{checks - len(failures)} of {checks} checks passed")
    for failure in failures:
        print("FAILED:", failure)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
