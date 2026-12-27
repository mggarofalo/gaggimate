## Why

A display that requires pairing stops requiring it whenever it boots into setup access-point mode.

- At boot the display tries the home Wi-Fi for 10 seconds. If that fails it starts its setup access point and stays there until the next restart.
- In that mode no request is checked: `client_auth::check` answers `Exempt` for every request and `socketMayStay` keeps every socket, whatever the "require pairing" switch says.
- A router usually takes longer than 10 seconds to come back after a power cut. The display then serves every `/api/` request and the WebSocket, unsigned, to anyone who can join its access point. The access point's password is fixed, stored, and shown as a QR code on the screen, so a past guest may have it.

The exemption was there so that first-time setup works. It is not needed for that: a new display has the switch off, and with the switch off an unsigned request is handled anyway.

## What Changes

- Setup access-point mode is no longer a special case. The "require pairing" switch decides there exactly as it does on the home network: off, unsigned requests are handled and counted; on, they are answered 401 `unpaired`, and unsigned WebSockets are refused or closed.
- `Verdict::Exempt` and the access-point flag are removed from `ClientAuth.h`, and `ClientAuthPlugin` no longer listens for the Wi-Fi mode.

Runs on the display only. `PROTOCOL_VERSION` does not change. No controller code changes, and nothing is flashed.

What this means for the owner:

- A new display, or one with the switch off, behaves as before in setup mode. The one visible difference is that a request carrying a token that does not check out is answered 401 there too, as on the home network.
- With the switch on, a browser that joins the access point is asked to pair. Pairing works there: the panel on the touch screen builds its address from the access point's when Wi-Fi is not connected, and the access point's address is an allowed origin. The browser's key is kept per origin, so a browser already paired on the home network pairs again on `http://4.4.4.1` and takes one more of the 8 slots. Revoke it at the screen afterwards.
- So an owner who changed the Wi-Fi password, with pairing required, joins the access point, pairs at the screen, and enters the new password in the web UI. The other ways are unchanged: turn the switch off at the screen first, or send the credentials over USB serial (Improv), which this change does not touch. The touch screen has no Wi-Fi settings of its own.

Out of scope:

- Retrying the home Wi-Fi from setup mode, and the unused `wifiApTimeout` setting. The owner declined it: "availability is overkill. restarting is trivial."
- New settings and changes to the touch UI or the web UI. The web UI already shows its pairing dialog when an unsigned request is answered 401, on any origin.
- Improv over USB serial, and the access point's own password.

Upstream candidate: no. Client pairing is a fork addition.

## Capabilities

### New Capabilities

None.

### Modified Capabilities
- `client-pairing`: setup access-point mode is no longer exempt from the check on requests or from the rules for open WebSockets.

## Impact

- Edited fork files: `src/display/core/ClientAuth.h`, `src/display/plugins/ClientAuthPlugin.{h,cpp}`, `test/test_client_auth/test_client_auth.cpp`, `scripts/client_auth_simtest.py`.
- No upstream file is edited and no path is added, so "What differs from upstream" in FORK.md is unchanged.
