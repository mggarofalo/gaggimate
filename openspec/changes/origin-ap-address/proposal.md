## Why

The origin check accepts the setup access point's address, 4.4.4.1, as one of the device's own hosts at all times. That address is a routable public one (it is chosen so that phones treat the access point as having internet). When the display is on the home network and its access point is down, a page served from the real 4.4.4.1 passes the origin check. Client pairing, when required, still refuses its requests.

## What Changes

- The access point's address is one of the allowed hosts only while the access point is up (the Wi-Fi mode includes the access point). The check reads the live mode on every request, so it holds whether the access point stays up for the whole run or is taken down when the station joins.

Runs on the display only. `PROTOCOL_VERSION` does not change. Not a breaking change: the web UI reached through the access point is served while the access point exists, as before.

Out of scope: when the access point is started or stopped (the Wi-Fi start-up change), and the address itself.

Upstream candidate: no. The origin check is the fork's.

## Capabilities

### New Capabilities

None.

### Modified Capabilities
- `web-request-policy`: the access point's address is an allowed host only while the access point is up.

## Impact

- Edited (fork files): `src/display/core/RequestOrigin.h`, `test/test_origin_policy/`.
- A new display build has to be flashed or installed through the update flow.
