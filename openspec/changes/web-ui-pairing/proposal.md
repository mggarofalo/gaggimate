## Why

`client-pairing` (released as `v1.10.0-fork3`) lets the display require a signed token on every `/api/` request and on the WebSocket upgrade. The web UI the display serves cannot sign anything, so turning "require pairing" on locks every browser out: the page loads, and every request it makes is answered 401. The switch cannot be used until the web UI is a paired client like any other.

A smaller gap from an earlier review is closed here too: the Grind-by-Sync routes that take a body act on it before the server's Origin check runs, so with Grind-by-Sync enabled a page on another site can post to them.

## What Changes

- A browser can pair itself with the display from the web UI: by opening the address in the QR code on the pairing panel (the code is in the URL fragment), or by typing the code shown under it into a pairing dialog.
- A paired browser signs every request the web UI makes to a protected path and signs the WebSocket URL, following the client rule in `client-pairing` (fetch `boot`, sign, and after a 401 fetch `boot` again and retry once).
- The key is kept in the browser's `localStorage`, one per origin. The spec states who can read it there.
- When the display refuses the browser (no key while pairing is required, or a key it no longer accepts), the web UI says so in a dialog and offers to pair again. Settings, System shows whether this browser is paired and lets the owner pair it or forget its key.
- A browser that has no key sends exactly the requests it sends today, so nothing changes while the switch is off.
- The Grind-by-Sync body handlers discard the body of a request whose `Origin` is not allowed, as the profile image upload already does.

Runs on the display: the web UI it serves, and one condition in the Grind-by-Sync plugin. `PROTOCOL_VERSION` does not change and the controller is untouched. The wire scheme, the endpoints and the touch-screen panel are unchanged.

Out of scope: the bridge (its own repository and change), a native phone app, upstream's Capacitor app shell (it calls `fetch` and opens its socket against another host; it does not sign and cannot add a machine while pairing is required), TLS, translating the new dialog (its text is English only), and turning the switch on, which is the owner's action at the screen.

Upstream candidate: with `client-pairing`, as one piece. The Grind-by-Sync condition could go alone with `web-request-policy`.

## Capabilities

### New Capabilities

None.

### Modified Capabilities
- `client-pairing`: the served web UI pairs a browser (from the QR code's address or a typed code), stores the key, signs its requests and the WebSocket, recovers from a refusal once and then tells the user, and changes nothing for a browser without a key.
- `web-request-policy`: the Grind-by-Sync body handlers check the origin themselves.

## Impact

- New files: `web/src/services/sha256.js`, `auth.js` and `deviceAuth.js`; `web/src/components/PairingPrompt.jsx` and `PairingCard.jsx`; `web/test/sha256.test.js`, `auth.test.js` and `device-auth.test.js`; `scripts/web_pairing_simtest.py` (drives a real browser against the simulator); `src/display/core/RequestOrigin.h`.
- Edited upstream files: `web/src/index.jsx` (start signing before the first request, mount the dialog), `web/src/services/ApiService.js` (the socket is opened through `deviceAuth.js`), `web/src/pages/Settings/tabs/SystemTab.jsx` (shows the pairing card), `src/display/plugins/mahlkonig/MahlkonigPlugin.cpp` (the origin condition), `src/display/plugins/WebUIPlugin.cpp` (its origin check now calls the shared function).
- No new dependency in `web/package.json`. The browser test uses Playwright from outside the repository and is not part of CI.
- Clients other than the web UI: none affected.
