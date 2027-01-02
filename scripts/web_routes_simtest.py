#!/usr/bin/env python3
"""Checks in a real browser, against the desktop simulator, that every page of the web UI opens, and what the web UI
does when the code of a page fails to load (openspec/specs/web-route-loading/spec.md).

Starts the simulator as scripts/client_auth_simtest.py does and opens the web UI it serves. Each page and each
Settings tab is opened by its address and must draw with no script error. Then the browser's requests for files under
/assets/ are made to fail, as when the display stops sending: once (the page must still open, stylesheet included),
and every time (the page area must say so and offer Reload, for a page and for a Settings tab).

    scripts/build_webui.sh && pio run -e display-sim
    uv run --with playwright scripts/web_routes_simtest.py [--browser chrome|webkit] [--port 8096] [--shots DIR]

Needs the Python package playwright and Google Chrome, or for --browser webkit the engine `playwright install webkit`
fetches. Not part of CI. Exits 0 when every check passes.
"""

import argparse
import collections
import json
import pathlib
import shutil
import sys
import tempfile
import urllib.parse

from playwright.sync_api import TimeoutError as PlaywrightTimeout
from playwright.sync_api import sync_playwright

import client_auth_simtest as sim
from client_auth_simtest import check, section

# The address the browser uses. The display's Origin check (web-request-policy) is told to allow it.
HOST = "127.0.0.1"

# Each address and a heading its page shows once it has drawn; None where the page has no heading.
ROUTES = [
    ("/", None),
    ("/profiles", "Profiles"),
    ("/history", "Shot History"),
    ("/analyzer", "Deep Dive Shot Analyzer"),
    ("/statistics", "Statistics"),
    ("/dashboard-settings", "Dashboard Settings"),
    ("/settings", "User Preferences"),
    ("/settings/machine", "Machine Configuration"),
    ("/settings/calibration", "PID Autotune"),
    ("/settings/plugins", "Plugins"),
    ("/settings/bluetooth", "Bluetooth Devices"),
    ("/settings/system", "System Version & Updates"),
    ("/nowhere", "404"),
]
AREA = ".grid.min-h-0 > .min-h-0"  # where the router draws the page, beside the navigation
NOTICE = "#route-load-error"
# The two waits of web/src/utils/chunkRetry.js, and room for three failed transfers.
GIVE_UP_MS = 1000 + 3000 + 8000


class Tab:
    """One browser profile with one page, a record of its script errors, and a way to lose its asset requests."""

    def __init__(self, browser, base):
        self.base = base
        self.context = browser.new_context(viewport={"width": 1280, "height": 900})
        self.page = self.context.new_page()
        self.errors = []
        self.requests = collections.Counter()  # by path, while asset requests are being lost
        self.lose = None  # how many requests for one file fail before one is let through; None loses nothing
        self.page.on("pageerror", lambda error: self.errors.append(str(error)))
        self.context.route("**/assets/**", self._asset)

    def _asset(self, route):
        if self.lose is None:
            route.continue_()
            return
        path = urllib.parse.urlsplit(route.request.url).path
        self.requests[path] += 1
        if self.requests[path] <= self.lose:
            route.abort("connectionreset")
        else:
            route.continue_()

    def open(self, path):
        self.page.goto(self.base + path)
        self.settle()

    def settle(self, ms=500):
        try:
            self.page.wait_for_load_state("networkidle", timeout=10000)
        except PlaywrightTimeout:
            pass
        self.page.wait_for_timeout(ms)

    def shows(self, selector, ms=GIVE_UP_MS, **options):
        try:
            self.page.locator(selector, **options).first.wait_for(timeout=ms)
            return True
        except PlaywrightTimeout:
            return False

    def heading(self, text, ms=GIVE_UP_MS):
        return self.shows("h1, h2", ms, has_text=text)

    def area_text(self):
        area = self.page.locator(AREA)
        return area.inner_text().strip() if area.count() else ""

    def stylesheets(self):
        """Whether each stylesheet the page links has loaded."""
        # A link whose request failed still has a sheet, in Chrome and in WebKit; reading its rules throws.
        return self.page.evaluate("""[...document.querySelectorAll('link[rel=stylesheet]')].map(link => {
            try { return link.sheet.cssRules.length > 0; } catch (error) { return false; } })""")

    def lost(self, suffix):
        """The files with that ending of which a request was lost."""
        return sorted(path for path, count in self.requests.items() if path.endswith(suffix) and count >= 1)

    def shot(self, shots, name):
        if shots:
            self.page.screenshot(path=str(shots / f"{name}.png"))

    def close(self):
        self.context.close()


def every_route_opens(tab):
    section("Every page opens by its address, with no script error")
    for path, heading in ROUTES:
        tab.errors.clear()
        tab.open(path)
        drew = tab.heading(heading, 5000) if heading else len(tab.area_text()) > 0
        check(drew and not tab.errors, f"{path} draws" + (f" “{heading}”" if heading else ""),
              tab.errors or tab.area_text()[:80])
    tab.open("/")
    tab.errors.clear()
    tab.page.locator("a[href='/settings']").first.click()
    check(tab.heading("User Preferences", 5000) and not tab.errors, "Settings opens from the navigation", tab.errors)


def first_transfer_lost(tab, shots):
    section("The first transfer of a page's files is lost")
    tab.open("/")
    tab.lose = 1
    tab.page.locator("a[href='/statistics']").first.click()
    check(tab.heading("Statistics"), "Statistics opens from the navigation with no reload", tab.area_text()[:80])
    scripts, sheets = tab.lost(".js"), tab.lost(".css")
    check(len(scripts) > 0 and all(tab.requests[path] >= 2 for path in scripts),
          "its script was asked for again after the lost request", dict(tab.requests))
    check(len(sheets) > 0 and all(tab.requests[path] >= 2 for path in sheets),
          "its stylesheet was asked for again after the lost request", dict(tab.requests))
    check(all(tab.stylesheets()), "every stylesheet of the page has loaded", tab.stylesheets())
    check(tab.page.locator(NOTICE).count() == 0, "no notice is shown")
    tab.shot(shots, "1-statistics-after-a-lost-transfer")


def never_arrives(tab, shots):
    section("A page's files never arrive")
    tab.open("/")
    tab.lose = float("inf")
    tab.page.locator("a[href='/profiles']").first.click()
    check(tab.shows(NOTICE), "the page area says the page could not be loaded", tab.area_text()[:80])
    notice = tab.page.locator(NOTICE)
    text = notice.inner_text() if notice.count() else ""
    check("could not be loaded" in text and notice.get_by_role("button", name="Reload").count() == 1,
          "the notice offers Reload", text)
    check(max(tab.requests.values(), default=0) == 3, "the page's script was asked for three times", dict(tab.requests))
    check(tab.page.locator("a[href='/settings']").count() > 0, "the navigation is still there")
    tab.shot(shots, "2-page-could-not-be-loaded")

    tab.page.locator("a[href='/']").first.click()
    tab.settle()
    check(tab.page.locator(NOTICE).count() == 0 and len(tab.area_text()) > 0, "the dashboard still opens from the navigation")
    tab.page.locator("a[href='/profiles']").first.click()
    check(tab.shows(NOTICE, 2000), "back on the page, the notice is still there")

    tab.lose = None  # the display sends again
    reload = tab.page.locator(NOTICE).get_by_role("button", name="Reload")
    if not reload.count():
        check(False, "Reload shows the page once the files arrive", "there is no Reload button")
        return
    with tab.page.expect_navigation():
        reload.click()
    check(tab.heading("Profiles"), "Reload shows the page once the files arrive", tab.area_text()[:80])
    check(tab.page.locator(NOTICE).count() == 0, "and the notice is gone")


def tab_never_arrives(tab, shots):
    section("The files of a Settings tab never arrive")
    tab.open("/settings")
    check(tab.heading("User Preferences", 5000), "Settings opens")
    tab.lose = float("inf")
    tab.page.locator("a[href='/settings/machine']").first.click()
    check(tab.shows(NOTICE), "the tab area says the page could not be loaded", tab.area_text()[:80])
    check(tab.page.locator(NOTICE).get_by_role("button", name="Reload").count() == 1, "and offers Reload")
    check(tab.page.locator("a[href='/settings/general']").count() > 0, "the tabs are still there")
    tab.shot(shots, "3-tab-could-not-be-loaded")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--program", default=sim.ROOT / ".pio" / "build" / "display-sim" / "program", type=pathlib.Path)
    parser.add_argument("--port", default=8096, type=int)
    parser.add_argument("--browser", default="chrome", choices=["chrome", "webkit"])
    parser.add_argument("--shots", type=pathlib.Path, help="save screenshots here")
    parser.add_argument("--headed", action="store_true", help="show the browser")
    args = parser.parse_args()
    if not args.program.exists():
        raise SystemExit(f"{args.program} not found: run `scripts/build_webui.sh && pio run -e display-sim` first")
    shots = args.shots.resolve() if args.shots else None
    if shots:
        shots.mkdir(parents=True, exist_ok=True)

    workdir = pathlib.Path(tempfile.mkdtemp(prefix="gm-web-routes-"))
    (workdir / "sim_data" / "nvs").mkdir(parents=True)
    (workdir / "sim_data" / "nvs" / "controller.json").write_text(json.dumps({"setup_ok": "1"}))
    device = sim.Device(args.program.resolve(), args.port, workdir)
    base = f"http://{HOST}:{args.port}"
    try:
        device.start()
        status, _ = device.request("POST", "/api/settings", sim.FORM, f"allowedOrigin={HOST}")
        if status != 200:
            raise SystemExit(f"the simulator did not take the allowed origin ({status})")
        with sync_playwright() as playwright:
            if args.browser == "chrome":
                browser = playwright.chromium.launch(channel="chrome", headless=not args.headed)
            else:
                browser = playwright.webkit.launch(headless=not args.headed)
            print(f"{args.browser} {browser.version}")
            # A new profile for each part: a browser keeps a module it has loaded, and a notice stays until a reload.
            for part in (every_route_opens, first_transfer_lost, never_arrives, tab_never_arrives):
                tab = Tab(browser, base)
                try:
                    part(tab) if part is every_route_opens else part(tab, shots)
                finally:
                    tab.close()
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
