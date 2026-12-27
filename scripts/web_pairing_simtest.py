#!/usr/bin/env python3
"""End-to-end check of the web UI's client pairing, with a real browser against the desktop simulator.

Starts the simulator as scripts/client_auth_simtest.py does, opens the web UI it serves in Chrome, and checks what
openspec/specs/client-pairing/spec.md says about the web UI: a browser that was never paired behaves as before,
pairing from the QR code's address, pairing by typing, every request signed (the display's count of unsigned
requests stays at zero), the WebSocket, a display restart, the switch on, a second origin, setup access-point mode, and a revoked browser.

The browser reaches the simulator as http://gaggimate.local:<port>, so the page is on a plain http address that
is not a secure context, as on the real machine: there is no crypto.subtle there.

    scripts/build_webui.sh && pio run -e display-sim
    uv run --with playwright scripts/web_pairing_simtest.py [--port 8098] [--shots DIR]

Needs Google Chrome and the Python package playwright. Not part of CI. Exits 0 when every check passes.
"""

import argparse
import json
import pathlib
import shutil
import sys
import tempfile
import time
import urllib.parse

from playwright.sync_api import TimeoutError as PlaywrightTimeout
from playwright.sync_api import sync_playwright

import client_auth_simtest as sim
from client_auth_simtest import check, section

HOST = "gaggimate.local"  # the display's default mDNS name, which its Origin check allows
AP_ADDRESS = "4.4.4.1"  # the setup access point's address; mapped to the simulator like HOST
STORAGE_KEY = "gaggimate.client"
IPHONE = ("Mozilla/5.0 (iPhone; CPU iPhone OS 18_5 like Mac OS X) AppleWebKit/605.1.15 (KHTML, like Gecko) "
          "Version/18.5 Mobile/15E148 Safari/604.1")
SHOT = b"not a real shot file, only bytes to fetch"


def protected(path):
    return path == "/ws" or (path.startswith("/api/") and path not in ("/api/auth", "/api/pair"))


class Tab:
    """One browser profile with one page, and a record of what the page asked the display for."""

    def __init__(self, browser, base, **context):
        self.base = base
        self.context = browser.new_context(**context)
        self.page = self.context.new_page()
        self.requests = []   # {method, path, signed}
        self.refusals = []   # "METHOD path" of every 401
        self.sockets = []    # {url, frames, closed}
        self.page.on("request", self._request)
        self.page.on("response", self._response)
        self.page.on("websocket", self._socket)

    def _request(self, request):
        url = urllib.parse.urlsplit(request.url)
        if url.netloc == urllib.parse.urlsplit(self.base).netloc:
            self.requests.append({"method": request.method, "path": urllib.parse.unquote(url.path),
                                  "signed": "x-gm-auth" in request.headers})

    def _response(self, response):
        if response.status == 401:
            self.refusals.append(f"{response.request.method} {urllib.parse.urlsplit(response.url).path}")

    def _socket(self, socket):
        record = {"url": socket.url, "frames": 0, "closed": False}
        self.sockets.append(record)
        socket.on("framereceived", lambda _: record.__setitem__("frames", record["frames"] + 1))
        socket.on("close", lambda _: record.__setitem__("closed", True))

    def mark(self):
        return len(self.requests), len(self.refusals)

    def unsigned_since(self, mark):
        return [f"{r['method']} {r['path']}" for r in self.requests[mark[0]:] if protected(r["path"]) and not r["signed"]]

    def signed_since(self, mark):
        return [r["path"] for r in self.requests[mark[0]:] if r["signed"]]

    def paths_since(self, mark):
        return [r["path"] for r in self.requests[mark[0]:]]

    def refused_since(self, mark):
        return self.refusals[mark[1]:]

    def open(self, path="/"):
        self.sockets.clear()  # a page load ends the sockets of the page before it, and Chrome reports no close for them
        self.page.goto(self.base + path)
        self.settle()

    def settle(self, ms=1500):
        """Lets the page finish what it started: its lazy chunks, its requests and the socket."""
        try:
            self.page.wait_for_load_state("networkidle", timeout=10000)
        except PlaywrightTimeout:
            pass
        self.page.wait_for_timeout(ms)

    def live_socket(self):
        """The page's open WebSocket that has received something, if it has one."""
        live = [s for s in self.sockets if not s["closed"] and s["frames"] > 0]
        return live[-1] if live else None

    def wait_for_socket(self, seconds=20):
        deadline = time.time() + seconds
        while time.time() < deadline:
            if self.live_socket():
                return self.live_socket()
            self.page.wait_for_timeout(250)
        return None

    def stored(self):
        text = self.page.evaluate(f"localStorage.getItem('{STORAGE_KEY}')")
        return json.loads(text) if text else None

    def dialog_title(self, seconds=0):
        title = self.page.locator("#pairing-title")
        if seconds:
            try:
                title.wait_for(timeout=seconds * 1000)
            except PlaywrightTimeout:
                return None
        return title.inner_text() if title.count() else None

    def fetch(self, path, **options):
        """A fetch made by the page itself, as any of the web UI's own calls: [status, text]."""
        return self.page.evaluate(
            "async ([path, options]) => { const r = await fetch(path, options); return [r.status, await r.text()]; }",
            [path, options])

    def shot(self, shots, name):
        if shots:
            self.page.screenshot(path=str(shots / f"{name}.png"))


def fragment_of(state):
    cid, code = state["typed"].split("-", 1)
    return f"gm1.{cid}.{code.replace('-', '')}"


def clients(device):
    return {c["cid"]: c["name"] for c in device.pairing()["clients"]}


def never_paired(device, tab, shots):
    section("Switch off: a browser that was never paired behaves as before")
    before = device.pairing()["unsigned"]
    mark = tab.mark()
    tab.open("/")
    insecure = tab.page.evaluate("[window.isSecureContext, typeof crypto.subtle]")
    check(insecure == [False, "undefined"], "the page is on a plain http address with no crypto.subtle", insecure)
    socket = tab.wait_for_socket()
    check(socket is not None and "gm=" not in socket["url"], "its WebSocket opens, unsigned", socket)
    check("/api/auth" not in tab.paths_since(mark), "it never asks for /api/auth")
    check(tab.signed_since(mark) == [], "it sends no token", tab.signed_since(mark))
    check(tab.refused_since(mark) == [], "nothing is refused", tab.refused_since(mark))
    check(tab.dialog_title() is None, "no pairing dialog appears")
    check(tab.stored() is None, "nothing is stored")
    check(device.pairing()["unsigned"] > before, "the display counts its requests as unsigned")
    tab.shot(shots, "1-never-paired-switch-off")


def pair_from_qr(device, tab, shots):
    section("Pairing from the QR code's address (a phone)")
    state = device.pairing("open")
    fragment = fragment_of(state)
    mark = tab.mark()
    tab.open("/#" + fragment)
    check(tab.page.url == tab.base + "/", "the code is gone from the address bar", tab.page.url)
    paths = tab.paths_since(mark)
    first_api = next((p for p in paths if p.startswith("/api/") or p == "/ws"), None)
    check(first_api == "/api/auth" and "/api/pair" in paths, "the first thing it asks the display is to pair", paths[:12])
    record = tab.stored()
    check(record is not None and sorted(record) == ["cid", "id", "key", "name", "v"], "the key is stored", record and sorted(record))
    check(record is not None and fragment.split(".")[2] not in json.dumps(record), "the pairing code is not stored")
    check(clients(device).get(state["cid"]) == "Safari on iPhone", "the display lists it under a name derived from the browser", clients(device))
    check(not device.pairing()["pairing"], "the pairing window is closed")
    socket = tab.wait_for_socket()
    check(socket is not None and "gm=v1." in socket["url"], "its WebSocket opens, signed", socket)
    check(tab.unsigned_since(mark) == [], "every protected request it sent is signed", tab.unsigned_since(mark))
    check(tab.refused_since(mark) == [], "nothing is refused", tab.refused_since(mark))
    check(tab.dialog_title() is None, "no pairing dialog appears")
    tab.shot(shots, "2-paired-from-qr-code")

    tab.open("/settings/system")
    tab.page.go_back()
    tab.settle(500)
    check(tab.page.url == tab.base + "/", "going back does not bring the code back", tab.page.url)
    return state["cid"]


def pair_by_typing(device, tab, shots):
    section("Pairing by typing, from Settings, while pairing is not required")
    page = tab.page
    tab.open("/settings/system")
    status = page.locator("#pairing-status")
    check("not paired" in status.inner_text(), "Settings, System says this browser is not paired", status.inner_text())
    page.get_by_role("button", name="Pair this browser").click()
    check(tab.dialog_title() == "Pair this browser", "the pairing dialog opens", tab.dialog_title())
    tab.shot(shots, "3-pairing-dialog")

    mark = tab.mark()
    page.fill("#pairing-code", "3-AAAQE-AYEAU")
    page.get_by_role("button", name="Pair", exact=True).click()
    error = page.locator("#pairing-error")
    error.wait_for()
    check("not complete" in error.inner_text(), "a code that is too short is called not complete", error.inner_text())
    check(tab.paths_since(mark) == [], "and nothing is sent for it", tab.paths_since(mark))

    page.fill("#pairing-code", "3-AAAQE-AYEAU-DAOCA-JBIFQ-YDIOB-4")
    page.get_by_role("button", name="Pair", exact=True).click()
    page.wait_for_function("document.querySelector('#pairing-error')?.textContent.includes('did not accept')")
    check(tab.stored() is None, "a well-formed code with no pairing window open is not accepted")
    tab.shot(shots, "4-code-not-accepted")

    page.get_by_role("button", name="Cancel").click()
    check(tab.dialog_title() is None, "Cancel closes the dialog")
    page.get_by_role("button", name="Pair this browser").click()

    state = device.pairing("open")
    typed = state["typed"].lower().replace("-", " ")  # as someone might type it: lower case, spaces for dashes
    page.fill("#pairing-code", typed)
    page.fill("#pairing-name", "Desk")
    with page.expect_navigation():
        page.get_by_role("button", name="Pair", exact=True).click()
    tab.settle()
    text = page.locator("#pairing-status").inner_text()
    check(f"client {state['cid']}" in text and "Desk" in text, "after the reload Settings shows the slot and name", text)
    check(clients(device).get(state["cid"]) == "Desk", "the display lists it as Desk", clients(device))
    check(tab.dialog_title() is None, "the dialog is gone")
    page.locator("#pairing-status").scroll_into_view_if_needed()
    tab.shot(shots, "5-settings-paired")
    return state["cid"]


def tour(tab, what):
    """Uses the web UI as its owner would: dashboard, a settings save, profiles and an image, shot files, the core dump."""
    page = tab.page
    mark = tab.mark()
    tab.open("/")
    socket = tab.wait_for_socket()
    check(socket is not None and "gm=v1." in socket["url"], f"{what}: the dashboard's WebSocket is open and signed", socket)

    tab.open("/settings")
    with page.expect_response(lambda r: r.url.endswith("/api/settings") and r.request.method == "POST") as saved:
        page.get_by_role("button", name="Save Settings").first.click()
    check(saved.value.status == 200, f"{what}: a settings save is accepted", saved.value.status)

    tab.open("/profiles")
    image = "/api/profiles/image?id=" + urllib.parse.quote(first_profile_id(tab))
    status, _ = tab.fetch(image)
    check(status in (200, 404), f"{what}: a profile image request is answered (200, or 404 when there is none)", status)

    tab.open("/history")
    status, body = tab.fetch("/api/history/000001.slog")
    check((status, body) == (200, SHOT.decode()), f"{what}: a shot file loads", (status, body[:40]))
    status, _ = tab.fetch("/api/history/a+b.slog")
    check(status == 404, f"{what}: a path with a plus sign is signed as the server reads it (404, not 401)", status)

    tab.open("/settings/system")
    with page.expect_response(lambda r: "/api/core-dump" in r.url) as dump:
        page.get_by_role("button", name="Download Support Data").click()
    check(dump.value.status != 401, f"{what}: the core dump request is accepted ({dump.value.status})", dump.value.status)
    tab.settle(500)

    paths = set(tab.paths_since(mark))
    wanted = {"/api/settings", "/api/history/index.bin", "/api/history/000001.slog", "/api/core-dump", "/api/profiles/image"}
    check(wanted <= paths, f"{what}: the tour reached settings, history, a shot file, the core dump and a profile image", wanted - paths)
    check(tab.unsigned_since(mark) == [], f"{what}: every protected request is signed", tab.unsigned_since(mark))
    check(tab.refused_since(mark) == [], f"{what}: nothing is refused", tab.refused_since(mark))
    live = tab.live_socket()
    check(live is not None, f"{what}: the WebSocket is up at the end", tab.sockets[-3:])


def first_profile_id(tab):
    """The id of the selected profile, from the settings the page can read."""
    status, body = tab.fetch("/api/settings")
    settings = json.loads(body) if status == 200 else {}
    return settings.get("selectedProfile") or "default"


def restart(device, tab):
    section("The display restarts while a paired browser has the web UI open")
    tab.open("/")
    check(tab.wait_for_socket() is not None, "the paired browser's WebSocket is up before the restart")
    old = device.auth()["boot"]
    device.stop()
    device.start()
    check(device.auth()["boot"] != old, "the display has a new per-boot value")
    mark = tab.mark()
    status, _ = tab.fetch("/api/status")
    check(status == 200, "the open page's next request succeeds", status)
    attempts = [p for p in tab.paths_since(mark) if p in ("/api/status", "/api/auth")]
    check(attempts.count("/api/status") <= 2, "with at most one retry", attempts)
    tab.sockets.clear()
    socket = tab.wait_for_socket(45)
    check(socket is not None and "gm=v1." in socket["url"], "its WebSocket comes back, signed", tab.sockets[-3:])
    check(tab.dialog_title() is None, "no pairing dialog appears")
    check(tab.unsigned_since(mark) == [], "it sent nothing unsigned while the display was away", tab.unsigned_since(mark))


def switch_off_zero_unsigned(device, desk, phone, shots):
    section("Switch off: the display's count of unsigned requests stays at zero while paired browsers are used")
    check(device.pairing()["unsigned"] == 0, "the count is zero after the restart", device.pairing()["unsigned"])
    tour(desk, "desktop")
    phone.open("/")
    check(phone.wait_for_socket() is not None, "the phone's dashboard loads too")
    phone.open("/history")
    state = device.pairing()
    check(state["unsigned"] == 0, "unsigned requests since boot: 0", state["unsigned"])
    desk.open("/")
    desk.shot(shots, "6-dashboard-paired")
    if shots:
        sim.show(device, "info")
        device.console("tap 240 320")
        device.console("wait 700")
        bmp = shots / "7-panel-unsigned-zero.bmp"
        device.console(f"shot {bmp}")
        sim.to_png(bmp)
        device.console("tap 308 382")  # Close
        sim.show(device, "standby")


def switch_on(device, desk, stranger, shots):
    section("Switch on")
    desk.open("/")
    socket = desk.wait_for_socket()
    stranger.open("/")
    check(stranger.wait_for_socket() is not None, "before the switch the unpaired browser's WebSocket is up")
    device.pairing("require on")
    desk.page.wait_for_timeout(3000)
    check(socket is not None and not socket["closed"], "the paired browser's open WebSocket survives the switch", socket)
    tour(desk, "switch on")
    desk.shot(shots, "8-dashboard-switch-on")

    title = stranger.dialog_title(20)
    check(title == "This machine requires pairing", "the unpaired browser, already open, is told the machine requires pairing", title)
    check(all(s["closed"] for s in stranger.sockets), "and its WebSocket has been closed", stranger.sockets)
    mark = stranger.mark()
    stranger.open("/")
    title = stranger.dialog_title(20)
    check(title == "This machine requires pairing", "and again when it loads the page afresh", title)
    check(stranger.page.locator("nav, aside").count() > 0, "the page itself still loads")
    check(stranger.signed_since(mark) == [], "it sends no token", stranger.signed_since(mark))
    check(stranger.page.get_by_role("button", name="Cancel").count() == 0, "the dialog cannot be dismissed")
    check(stranger.live_socket() is None, "it has no WebSocket", stranger.sockets)
    stranger.shot(shots, "9-requires-pairing")

    state = device.pairing("open")
    stranger.page.fill("#pairing-code", state["typed"])
    stranger.page.fill("#pairing-name", "Laptop")
    with stranger.page.expect_navigation():
        stranger.page.get_by_role("button", name="Pair", exact=True).click()
    stranger.settle()
    mark = stranger.mark()
    stranger.open("/")
    check(stranger.dialog_title() is None and stranger.wait_for_socket() is not None,
          "after pairing from that dialog it works", stranger.dialog_title())
    check(stranger.refused_since(mark) == [], "and nothing is refused", stranger.refused_since(mark))
    return state["cid"]


def second_origin(device, desk, port, shots):
    section("A second origin pairs separately")
    other = f"http://localhost:{port}"
    desk.page.goto(other + "/")
    title = desk.dialog_title(20)
    check(desk.stored() is None, "the key stored for gaggimate.local is not there on localhost")
    check(title == "This machine requires pairing", "so the same browser is unpaired on that address", title)
    desk.open("/")
    check(desk.dialog_title() is None and desk.stored() is not None, "and still paired on the first")


def stale_code(device, desk, shots):
    section("A QR code address that no longer works")
    before = desk.stored()
    desk.open("/settings/system")
    mark = desk.mark()
    # A tab that already shows the web UI is given the address: only the fragment changes.
    desk.page.evaluate("location.hash = '#gm1.7.AAAQEAYEAUDAOCAJBIFQYDIOB4'")
    error = desk.page.locator("#pairing-error")
    error.wait_for(timeout=15000)
    check("did not accept" in error.inner_text(), "the dialog says the code was not accepted", error.inner_text())
    check(desk.page.url == desk.base + "/settings/system", "the code is gone from the address bar", desk.page.url)
    check(desk.stored() == before, "the key the browser already held is kept")
    desk.shot(shots, "10-stale-code")
    desk.page.get_by_role("button", name="Cancel").click()
    check(desk.refused_since(mark) == [], "and it still works", desk.refused_since(mark))


def setup_access_point(device, browser, port, shots):
    section("Setup access-point mode: the web UI asks to pair on the access point's address")
    device.stop()
    device.start("--ap")
    tab = Tab(browser, f"http://{AP_ADDRESS}:{port}", viewport={"width": 390, "height": 844}, user_agent=IPHONE)
    mark = tab.mark()
    tab.open("/")
    title = tab.dialog_title(20)
    check(title == "This machine requires pairing", "a browser that joins the access point is told the machine requires pairing", title)
    check(tab.page.locator("nav, aside").count() > 0, "the page itself still loads")
    check(tab.refused_since(mark) != [] and tab.signed_since(mark) == [], "its unsigned requests are refused", tab.refused_since(mark)[:4])
    check(tab.live_socket() is None, "it has no WebSocket", tab.sockets)
    tab.shot(shots, "9-access-point-requires-pairing")

    state = device.pairing("open")
    mark = tab.mark()
    tab.open("/#" + fragment_of(state))
    check(clients(device).get(state["cid"]) == "Safari on iPhone", "pairing from the QR code's address works there", clients(device))
    socket = tab.wait_for_socket()
    check(socket is not None and "gm=v1." in socket["url"], "its WebSocket opens, signed", socket)
    check(tab.dialog_title() is None, "the dialog is gone")
    check(tab.unsigned_since(mark) == [] and tab.refused_since(mark) == [], "every request is signed and none is refused",
          (tab.unsigned_since(mark), tab.refused_since(mark)))
    tab.open("/settings")
    with tab.page.expect_response(lambda r: r.url.endswith("/api/settings") and r.request.method == "GET") as loaded:
        tab.page.reload()
    check(loaded.value.status == 200, "the settings page, where the Wi-Fi is set, loads its settings", loaded.value.status)
    tab.shot(shots, "10-access-point-paired")
    device.pairing(f"revoke {state['cid']}")
    tab.context.close()
    device.stop()
    device.start()


def revoked(device, desk, desk_cid, phone, phone_cid, shots):
    section("A revoked browser is told to pair again")
    desk.open("/")
    check(desk.wait_for_socket() is not None, "the browser is in use")
    device.pairing(f"revoke {desk_cid}")
    title = desk.dialog_title(30)
    check(title == "The machine no longer accepts this browser", "the open page says the machine no longer accepts it", title)
    forget = desk.page.get_by_role("button", name="Forget this browser’s key")
    check(forget.count() == 1, "and offers to forget the key")
    desk.shot(shots, "11-revoked")

    state = device.pairing("open")
    desk.page.fill("#pairing-code", state["typed"])
    desk.page.fill("#pairing-name", "Desk again")
    with desk.page.expect_navigation():
        desk.page.get_by_role("button", name="Pair", exact=True).click()
    desk.settle()
    mark = desk.mark()
    desk.open("/")
    check(desk.dialog_title() is None and desk.wait_for_socket() is not None, "pairing again from that dialog restores it")
    check(desk.refused_since(mark) == [] and desk.unsigned_since(mark) == [], "signed and accepted", desk.refused_since(mark))
    check(clients(device).get(state["cid"]) == "Desk again", "the display lists the new pairing", clients(device))

    section("Forgetting a refused key")
    phone.open("/")
    device.pairing(f"revoke {phone_cid}")
    title = phone.dialog_title(30)
    check(title == "The machine no longer accepts this browser", "a second revoked browser is told", title)
    with phone.page.expect_navigation():
        phone.page.get_by_role("button", name="Forget this browser’s key").click()
    phone.settle()
    check(phone.stored() is None, "forgetting removes the key")
    check(phone.dialog_title(20) == "This machine requires pairing", "with the switch on it is now simply unpaired")
    phone.shot(shots, "12-forgotten-switch-on")
    device.pairing("require off")
    mark = phone.mark()
    phone.open("/")
    check(phone.dialog_title() is None and phone.wait_for_socket() is not None, "with the switch off it works without signing")
    check(phone.signed_since(mark) == [] and phone.refused_since(mark) == [], "no token sent, nothing refused")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--program", default=sim.ROOT / ".pio" / "build" / "display-sim" / "program", type=pathlib.Path)
    parser.add_argument("--port", default=8098, type=int)
    parser.add_argument("--shots", type=pathlib.Path, help="save screenshots here")
    parser.add_argument("--headed", action="store_true", help="show the browser")
    args = parser.parse_args()
    if not args.program.exists():
        raise SystemExit(f"{args.program} not found: run `scripts/build_webui.sh && pio run -e display-sim` first")
    shots = args.shots.resolve() if args.shots else None
    if shots:
        shots.mkdir(parents=True, exist_ok=True)

    workdir = pathlib.Path(tempfile.mkdtemp(prefix="gm-web-pairing-"))
    (workdir / "sim_data" / "nvs").mkdir(parents=True)
    (workdir / "sim_data" / "nvs" / "controller.json").write_text(json.dumps({"setup_ok": "1"}))
    (workdir / "sim_data" / "littlefs" / "h").mkdir(parents=True)
    (workdir / "sim_data" / "littlefs" / "h" / "000001.slog").write_bytes(SHOT)
    device = sim.Device(args.program.resolve(), args.port, workdir)
    base = f"http://{HOST}:{args.port}"
    try:
        device.start()
        with sync_playwright() as playwright:
            browser = playwright.chromium.launch(
                channel="chrome", headless=not args.headed,
                args=[f"--host-resolver-rules=MAP {HOST} 127.0.0.1, MAP {AP_ADDRESS} 127.0.0.1"])
            desktop = {"viewport": {"width": 1280, "height": 900}}
            stranger = Tab(browser, base, **desktop)
            phone = Tab(browser, base, viewport={"width": 390, "height": 844}, user_agent=IPHONE)
            desk = Tab(browser, base, **desktop)

            never_paired(device, stranger, shots)
            phone_cid = pair_from_qr(device, phone, shots)
            desk_cid = pair_by_typing(device, desk, shots)
            stranger.page.goto("about:blank")
            restart(device, desk)
            switch_off_zero_unsigned(device, desk, phone, shots)
            switch_on(device, desk, stranger, shots)
            second_origin(device, desk, args.port, shots)
            stale_code(device, desk, shots)
            setup_access_point(device, browser, args.port, shots)
            revoked(device, desk, desk_cid, phone, phone_cid, shots)
            browser.close()
    finally:
        device.stop()
        shutil.rmtree(workdir, ignore_errors=True)

    print(f"\n{sim.checks - len(sim.failures)} of {sim.checks} checks passed")
    for failure in sim.failures:
        print("FAILED:", failure)
    return 1 if sim.failures else 0


if __name__ == "__main__":
    sys.exit(main())
