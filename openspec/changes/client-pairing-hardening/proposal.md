## Why

An independent security review of the client pairing change (PR #5, not yet merged or released) found one hole and several weaknesses:

- **Open WebSockets outlive the switch and a revoke.** The token is checked once, at the upgrade. A socket that was opened unsigned while pairing was not required keeps full control of the machine after the owner turns the requirement on, and a revoked client's open socket keeps working.
- A failed write to storage is only logged: the switch, a revoke or a pairing takes effect until the next restart and then silently reverts.
- Copies of a client key and of the pairing code are left on task stacks, which a core dump includes.
- The per-boot value is drawn before the radio is on, when the hardware generator is not documented to give true random numbers.
- The 401 reason tells an unknown slot from a wrong MAC, so anyone can learn which slots are in use; and `POST /api/pair` does less work when no window is open, which shows by timing whether one is.
- A `+` in a request path reaches the server as a space, which the spec does not say.

## What Changes

- Turning the requirement on closes every WebSocket that was not opened with a valid token; revoking a client closes that client's WebSockets. Messages from such a socket are dropped from that moment, whether or not the client honours the close.
- A pairing, a revoke or a change of the switch takes effect only if it was stored. A pairing that cannot be stored is answered 500 and leaves the window open; the panel says when a revoke or the switch could not be saved.
- Working copies of client keys and of the pairing code are overwritten when done.
- The per-boot value is drawn when the web server starts, after Wi-Fi is up.
- A token for an empty slot is answered `bad-mac`, the same as a wrong MAC, after the same work. The reason `unknown-client` is gone.
- `POST /api/pair` computes the proof whether or not a window is open.
- The spec says that `+` in a path is a space to the server, with a test vector.

Runs on the display only. `PROTOCOL_VERSION` does not change and the controller is untouched. Nothing here has been released, so no client depends on `unknown-client`.

Out of scope: who may read `/api/core-dump` (unchanged; noted for the owner), the web UI (phase 2), the bridge (phase 3).

Upstream candidate: with `client-pairing`, as one piece.

## Capabilities

### New Capabilities

None.

### Modified Capabilities
- `client-pairing`: open WebSockets follow the switch and the client list; changes take effect only when stored; one refusal reason for an unknown slot and a wrong MAC; pairing answers do not show whether a window is open; when the per-boot value is drawn; secrets are wiped; `+` in a path.

## Impact

- Edited fork files: `src/display/core/ClientAuth.h`, `PairingCode.h`, `PairingControl.h`, `src/display/plugins/ClientAuthPlugin.{h,cpp}`, `src/display/ui/default/PairingOverlay.cpp`, the native suites, `test/client_auth_vectors.py` and `.json`, `scripts/client_auth_simtest.py`, `sim/SimConsole.cpp`.
- Edited upstream files: `src/display/plugins/WebSocketHandler.cpp` and `.h` (tell the plugin when a socket opens and closes, drop messages from a socket it no longer admits, close one socket by id), `sim/web/ESPAsyncWebServer.{h,cpp}` (the request on the connect event, close by id), `sim/platform/Preferences.h` (a switch that makes writes fail, for the test).
- Clients: the 401 reason `unknown-client` becomes `bad-mac`. The client rule is unchanged (fetch `boot` again, retry once, then treat as not paired).
