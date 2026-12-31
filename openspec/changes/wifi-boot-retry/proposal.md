## Why

A display with stored Wi-Fi credentials that misses the 10 s join window at boot stays off the home network until someone restarts it.

- `Controller::setupWifi` waits 20 × 500 ms for an address. When the wait runs out it turns the station off, starts the setup access point and, by its own comment, "never connects until the next boot".
- Bench, 2026-12-31, the real display: the station associated 6.5 s after boot and had no address at 10 s. The display then sat in access-point mode, unreachable at its normal address, until it was reset. The next boot got an address 0.6 s after associating. A four-hour outage after an over-the-air update on 2026-12-27 probably had the same cause.
- A router that restarts after a power cut takes longer than 10 s, so the same thing follows every power cut that takes both down.

The archived change `setup-mode-pairing` left this out of scope, quoting the owner: "availability is overkill. restarting is trivial." It is taken up now on the orchestrator's reading of the owner's later "bulletproof and highest quality", and kept small for that reason.

## What Changes

- A display that has credentials and falls back to the setup access point tries the home network again every 30 s, for as long as it is in that state.
- It does not try while a client is associated with the setup access point, or while a firmware update runs. A client on the access point is someone using setup; an attempt takes the radio off the access point's channel for seconds, and would fail the wizard's network scan.
- When the station gets an address, the display leaves setup mode: it turns the access point and the captive-portal DNS off, starts time sync, and announces the connection as it does when it joins at boot, so mDNS, HomeKit, MQTT, the touch screen and the web UI's status follow. From then on it is in the state a boot-time join produces, and the existing station watchdogs apply.
- A display with no credentials does not try. A display with wrong credentials tries and fails, and its access point stays up. Both are set up through the access point as before.

Runs on the display only. `PROTOCOL_VERSION` does not change. No controller code changes.

Out of scope:

- The length of the boot window, and the unused `wifiApTimeout` setting.
- Returning to the access point when the home network is lost after a join. That is the station watchdogs' case, as after a boot-time join.
- New settings, screens or web UI. The touch screen and the web UI already follow the connection event.
- A limit on how long a client may hold the retries off (see design, Risks).

Upstream candidate: possibly, as a follow-up to upstream's access-point fallback. Not sent from here.

## Capabilities

### New Capabilities
- `wifi-rejoin`: what a display with stored credentials does after it misses the join window at boot, and what changes when it joins late.

### Modified Capabilities

None. `client-pairing` and `web-request-policy` already make no distinction between setup access-point mode and the home network; `wifi-rejoin` states that the change of mode at run time keeps it so, and tests it.

## Impact

- New: `src/display/core/WifiRejoin.h` (the rule, no Arduino types), `src/display/core/ControllerWifiRejoin.cpp` (the two `Controller` methods that apply it), `test/test_wifi_rejoin/`, `scripts/wifi_rejoin_simtest.py`.
- Edited upstream files: `src/display/core/Controller.h` and `.cpp`, `src/display/plugins/WebUIPlugin.cpp`, the simulator (`sim/platform/WiFi.h`, `sim/main.cpp`, `sim/SimConsole.cpp`, `sim/README.md`), `platformio.ini` (the native suite's line in the comment). See design.
