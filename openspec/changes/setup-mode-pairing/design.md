## Context

`client_auth::check` and `client_auth::socketMayStay` take a `Mode` of two flags, the switch and "setup access-point mode", and return early when the second is set. `ClientAuthPlugin` sets that flag from the `controller:wifi:connect` event. The display enters setup mode at any boot where the home Wi-Fi does not answer within 10 seconds (`Controller.cpp`, `WIFI_CONNECT_ATTEMPTS`) and leaves it only by restarting.

## Decisions

**No exemption, instead of "exempt while no client is paired".** The first proposal kept the exemption for a display with an empty client list. The two rules differ in one state only: switch on, no clients. That state is reachable (the panel's switch does not look at the client list, and revoking the last client leaves the switch on), and in it the narrower rule would leave setup mode open. It would also add a transition the plugin does not have today: when the first client pairs, unsigned sockets opened during the exemption would have to be closed. Dropping the exemption has neither problem and is a deletion. First-time setup is the same under both, because a new display has the switch off.

**Nobody is locked out.** The switch is changed only at the touch screen, so it can always be turned off there. Pairing in setup mode already works: `PairingOverlay.cpp` uses the access point's address when Wi-Fi is not connected, `/api/auth` and `/api/pair` are public, and `RequestOrigin.h` allows the access point's address as an origin. Captive-portal probes are not under `/api/`, so they stay public and the portal still opens the web UI, which then asks to pair.

**`Mode` becomes a `bool`.** With one flag left, `check` and `socketMayStay` take `required` directly. `Verdict::Exempt` goes; `isAllowed` compares against `Unsigned`, so the order of the remaining verdicts keeps it right.

**No refactoring step first.** The change only removes two early returns and the plumbing that fed them. There is nothing to reshape before it.

## Upstream files edited

None. Every file touched was added by the fork.

## Risks

- A captive-portal browser on a phone keeps its storage apart from the phone's normal browser, and may drop it when the portal sheet closes. A key paired there can be lost with it, leaving a used slot to revoke. Opening `http://4.4.4.1` in the normal browser avoids that. Not verified on a phone.
- Tested in the simulator and in native tests, not on the hardware.
