## 1. Refactor (behaviour unchanged)

- [x] 1.1 Extract `Controller::startTimeSync()` from `setupWifi`; `pio run -e display` and `-e display-sim` build

## 2. The rule

- [x] 2.1 `src/display/core/WifiRejoin.h`: armed or not, the 30 s interval, the holds for an access-point client and an update; `test/test_wifi_rejoin/` covers each scenario of the first three requirements, and `millis()` wrapping

## 3. The display applies it

- [x] 3.1 `ControllerWifiRejoin.cpp`: `retryHomeWifi()` and `leaveAccessPoint()`; `setupWifi` arms the rule when the join window is missed; `loop` calls both
- [x] 3.2 `WebUIPlugin` stops the captive DNS when the connect event says `AP=0`
- [x] 3.3 Simulator: joins that miss (`GAGGIMATE_SIM_WIFI_MISSES`, `wifi misses N`), `wifi clients N` and `wifi state` on the console; `scripts/wifi_rejoin_simtest.py` covers the late join, the hold while a client is associated, and the admitted requests on both sides of the join; `scripts/client_auth_simtest.py` still passes

## 4. Checks and bookkeeping

- [x] 4.1 FORK.md lists the new paths and edited upstream files; the suite is named in `platformio.ini`
- [x] 4.2 The checks in FORK.md under "CI"; `openspec validate wifi-boot-retry --strict`
