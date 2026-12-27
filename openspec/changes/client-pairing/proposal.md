## Why

Anything on the home network can read the machine's settings and shot history, drive it, start a firmware update and hold one of its three WebSocket slots: the display's web server has no notion of who is asking. The fork's Origin check only stops pages on other sites; a script that sends no `Origin` header is not checked.

This change adds the means to tell clients apart, without yet demanding it. A client is paired once at the touch screen and then signs every request. The requirement to be paired is a switch that ships off, so nothing changes for today's clients until each of them can sign.

This is phase 1 of four. Phase 2 teaches the device's web UI to pair and sign, phase 3 the telemetry bridge, and phase 4 is the owner turning the switch on.

## What Changes

- **Pairing at the touch screen.** Tapping the QR code on the info screen opens a pairing panel. "Pair" shows a one-time 128-bit code for 120 seconds, as a QR code (`http://<address>/#gm1.<slot>.<CODE>`) and as typeable characters. A client proves it knows the code with `POST /api/pair` and both sides derive a 32-byte key for that client. Up to 8 clients.
- **Signed requests.** A client sends `X-GM-Auth: v1.<slot>.<counter>.<mac>` (or `?gm=` on the WebSocket URL), an HMAC-SHA256 over a per-boot value, the counter, the method and the path. The device checks it before any handler runs and refuses a counter it has already seen.
- **Discovery.** `GET /api/auth` reports the device id, whether pairing is required and the per-boot value. mDNS `_gaggimate._tcp` gains `id` and `auth=1`.
- **A switch, off by default.** "Require pairing" lives on the pairing panel and nowhere else: no web API can read or change the client list, open a pairing window or flip the switch. While it is off, unsigned requests pass and are counted; a request that does carry a token is still checked, so a client can prove its signing before the switch is turned on.
- **The panel also lists paired clients**, each with a revoke button, and shows the number of unsigned requests since boot.
- **Handlers that receive a body check the token themselves**, because a body arrives before the server-wide check: the profile image upload (as it already does for the origin) and the Grind-by-Sync routes. A grinder cannot sign, so Grind-by-Sync, off by default, does not work once the switch is on.

Runs on the display only. `PROTOCOL_VERSION` does not change and the controller is untouched.

Out of scope:

- The web UI (`web/`) signing its requests and offering a pairing prompt (phase 2), the bridge (phase 3) and turning the requirement on (phase 4).
- TLS, signed or encrypted bodies and WebSocket messages, roles, key expiry, accounts, trust by source address.
- Pairing on headless builds: they have no screen, so the switch cannot be turned on there. The checking code is still compiled in.
- MQTT and HomeKit. Both are off by default and have their own access rules; the spec names them as separate surfaces.
- The upstream Capacitor app shell, which is not used here.

Upstream candidate: yes, once it has run here for a release. It is off by default and changes no behaviour until someone pairs a client and turns the switch on.

## Capabilities

### New Capabilities
- `client-pairing`: how a client is paired at the touch screen, how requests are signed and checked, which requests need a signature, where the client list is kept, and how the requirement is switched.

### Modified Capabilities
- `web-request-policy`: the profile image upload also discards body data from a request whose token is refused.

## Impact

- New: `src/display/core/ClientAuth.h`, `PairingCode.h`, `ClientTable.h`, `PairingControl.h`, `ClientStore.{h,cpp}`; `src/display/plugins/ClientAuthPlugin.{h,cpp}`; `src/display/ui/default/PairingOverlay.{h,cpp}`; `test/test_client_auth/`, `test/test_pairing_code/`, `test/test_client_table/`, `test/client_auth_vectors.json` and its generator; `sim/SimConsole.{h,cpp}`, `sim/platform/mbedtls/md.h`; `scripts/client_auth_simtest.py`.
- Edited upstream files: `src/display/core/Controller.cpp` (register the plugin), `src/display/plugins/WebUIPlugin.cpp` (one condition in the image upload), `src/display/plugins/mahlkonig/MahlkonigPlugin.cpp` (one condition in its body handler), `src/display/ui/default/DefaultUI.cpp` (attach the tap handler), `src/display/plugins/mDNSPlugin.cpp` (two TXT records), `sim/web/ESPAsyncWebServer.{h,cpp}`, `sim/main.cpp`, `sim/README.md`, `platformio.ini` (native suites and ArduinoJson for them), `FORK.md`.
- Existing clients (LAN browsers, the browser through the tunnel, the telemetry bridge) send no token and keep working unchanged while the switch is off.
- One mutex and one HMAC-SHA256 per signed request on the web server task. NVS is written only on pair, revoke and toggle.
