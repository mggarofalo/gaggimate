## Context

`Controller::setupWifi` joins the home network in station mode when credentials are stored. If no address arrives in 10 s it calls `WiFi.disconnect(true, true)`, sets `isApConnection`, switches to access-point-plus-station mode with auto-reconnect off, and starts the setup access point. The idle station is there for the setup wizard's scans (`req:wifi:scan`). `controller:wifi:connect` then goes out with `AP=1`.

What already exists and is kept:

- `WifiStaWatchdogPlugin` forces a reassociation when a station has been down 20 s, every 30 s. It skips access-point modes on purpose. It covers a display that joined and lost the network.
- `NetworkWatchdogPlugin` probes the gateway and reconnects or restarts. It starts on `controller:wifi:connect`.
- Since `setup-mode-pairing` (fork5), `client_auth::check` does not look at the Wi-Fi mode. `RequestOrigin.h` allows the station's and the access point's address as origins in every mode.
- The station event handlers `setupWifi` registers when credentials exist stay registered in fallback. An address sets `wifiConnectedPending`, and `Controller::loop` sends `controller:wifi:connect`.

So the missing parts are three: something starts an attempt, `isApConnection` is cleared when one succeeds, and the things only the boot path does (time sync) or only the access-point path undoes (the access point, the captive DNS) happen then.

## Decisions

**Drop the access point when the station joins.** The alternatives were to keep it until restart, or to keep it while a client is associated.

- The done state is then exactly the state of a boot-time join, which is the state both watchdogs, the touch screen and the web UI are written for. Nothing has to learn a fourth state ("joined, access point still up").
- The access point has a fixed stored password that the screen shows as a QR code. It should not stay on the air after it has stopped being needed.
- The captive DNS answers every name with 4.4.4.1 on every interface. Left running it would answer clients on the home network.
- In access-point-plus-station mode the access point follows the station's channel, so its clients are disturbed by the join anyway.
- Because attempts are not started while a client is associated (next decision), a join does not normally take the access point from under someone using it.

An independent reviewer who was given the situation without this leaning recommended the same, for the same reasons.

**No attempt while a client is associated with the access point.** An attempt scans all channels and, if it finds the network, moves the access point to that network's channel. For someone correcting wrong credentials through the access point that is a stall every 30 s, and a wizard scan that coincides with an attempt fails. In fallback the web UI is reachable only through the access point, so "a client is associated" also covers "a wizard scan may be running", and no separate check of the scan is needed. An attempt already in flight when a client associates is left to finish. The reviewer recommended the same rule.

**Fixed 30 s, no backoff.** It matches the station watchdog's interval, finds a restarted router within a minute, and gives DHCP 30 s on each attempt (the bench boot had associated and lacked only the address). With wrong credentials each attempt fails and nothing else happens. Auto-reconnect stays off in fallback: on, the framework would reconnect at once on every "no access point found" and scan continuously.

**Each attempt is `WiFi.disconnect(false)` then `WiFi.begin(ssid, password)`**, as `WifiStaWatchdogPlugin::forceReassoc` does. The credentials are passed each time because `disconnect(true, true)` at the end of the boot window cleared the driver's copy.

**The rule is a header; the glue is two `Controller` methods in a new file.** `WifiRejoin.h` holds the state (armed or not, time of the last attempt) and the decision, with no Arduino types, for `pio test -e native`. `ControllerWifiRejoin.cpp` defines `Controller::retryHomeWifi()` and `Controller::leaveAccessPoint()`. They are `Controller` members because they read and clear `isApConnection` and call the time-sync code, both private to `Controller`. The reviewer suggested putting the retry in `WifiStaWatchdogPlugin` instead; that file is upstream's and is not built into the simulator, and the plugin could not clear `isApConnection`, so the hand-over would still need `Controller`.

**`controller:wifi:disconnect` is not suppressed in fallback.** Each failed attempt raises it. Its listeners there do nothing that matters (mDNS is not running, the web UI drops dead sockets, the network watchdog is already stopped by the disconnect at the end of the boot window). Suppressing it would be one more edit to an upstream function.

**The web UI's status may show the old addresses for a moment.** `WebSocketHandler` sends a new socket the last slow status message it built, and builds one only while a socket is open. A browser that connects after the join can therefore first be told the access point's address, and is corrected by the next message, within a status period. That is upstream's caching and is so for every slow value; it is left alone.

**The requests admitted do not change with the mode.** Nothing in this change touches `ClientAuth.h`, `OriginPolicy.h` or `RequestOrigin.h`. What does differ between the modes, and how each follows the change:

| In setup mode | After the join | How it follows |
| --- | --- | --- |
| Captive DNS answers every name | Stopped | `WebUIPlugin` stops it when the event says `AP=0` |
| `req:wifi:scan` allowed | Refused, `notAp` | It reads the Wi-Fi mode on each request |
| Settings report `apMode: true` | `false` | `WebUIPlugin` takes it from the event |
| Screen shows the access point's join QR | Shows the device's address | `DefaultUI` takes it from the event |
| mDNS and HomeKit not started | Started | They start on an event with `AP=0` |
| Sockets opened through the access point | Gone with the access point | The client's link is gone; the display drops them as dead |

The per-boot value is not redrawn, so a browser's key and its tokens stay valid across the change. The simulator test checks the admitted requests on both sides of the change with pairing required and with it off.

## Upstream files edited

- `src/display/core/Controller.h`: two private method declarations, one for the extracted time sync, and the `wifi_rejoin::Rejoin` member. They are members of an upstream class.
- `src/display/core/Controller.cpp`: `startTimeSync()` extracted from `setupWifi` (refactor, own commit); one line in `setupWifi` that arms the retry when the boot window is missed; in `loop`, one call to `retryHomeWifi()` and one to `leaveAccessPoint()` before the connect event is sent. Call sites.
- `src/display/plugins/WebUIPlugin.cpp`: the connect handler stops the captive DNS when `AP=0`. `start()` returns early once the server runs, so nothing else would.
- `sim/platform/WiFi.h`, `sim/main.cpp`, `sim/SimConsole.cpp`, `sim/README.md`: the simulator's `begin()` can be told to miss (`GAGGIMATE_SIM_WIFI_MISSES` at start, `wifi misses N` on the console), `softAPgetStationNum()` reports what `wifi clients N` set, and `wifi state` prints the mode, the connection and the number of joins started. Without them the simulator cannot miss a join.
- `platformio.ini`: the new suite's line in the comment above `[env:native]`.

## Risks

- **A client that stays associated holds the retries off.** A phone that joined the setup access point during a router outage and stays on it keeps the display in setup mode until it leaves or the display restarts. That is today's behaviour in that case, not worse. A time limit was left out to keep this small.
- **Only hardware shows the radio's part.** That `WiFi.begin` in access-point-plus-station mode joins after `disconnect(true, true)`; that `WiFi.mode(WIFI_STA)` keeps the station associated (if it does not, the display is then in station mode with auto-reconnect on and the station watchdog armed, and rejoins by that path); that the web server's listener on 0.0.0.0:80 answers on the station's address after the access point is gone; that a phone can still associate with the access point between attempts; that mDNS, HomeKit and MQTT start cleanly on a first `AP=0` event that follows an `AP=1` one.
- **A join during a controller update over Bluetooth** is not started: attempts wait while an update runs.
