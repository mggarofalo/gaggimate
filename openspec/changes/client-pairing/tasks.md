## 1. Refactoring (behaviour unchanged)

- [x] 1.1 Simulator web shim: add request attributes (`setAttribute`, `hasAttribute`, `getAttribute`), parse query parameters and percent-decode the path before the WebSocket upgrade decision, and call a route's body handler before the middleware as the device does; the simulator still builds and serves the web UI

## 2. Rules, with their native suites

- [x] 2.1 Add `test/client_auth_vectors.py`, the generated `test/client_auth_vectors.json` and a host HMAC (`sim/platform/mbedtls/md.h`); add ArduinoJson to `[env:native]` and name the three suites in the comment above it in `platformio.ini`
- [x] 2.2 Add `src/display/core/ClientAuth.h` (token, canonical string, path classes, replay window, verdict) and `test/test_client_auth/`, including the check of route literals in `src/display/plugins/`
- [x] 2.3 Add `src/display/core/PairingCode.h` (base32, pairing strings, proof and key, pairing window) and `test/test_pairing_code/`
- [x] 2.4 Add `src/display/core/ClientTable.h` (records, encode, decode) and `test/test_client_table/`

## 3. Firmware

- [x] 3.1 Add `src/display/core/ClientStore.{h,cpp}` (NVS namespace `gm_clients`) and `src/display/core/PairingControl.h`
- [x] 3.2 Add `src/display/plugins/ClientAuthPlugin.{h,cpp}` (`/api/auth`, `/api/pair`, the middleware, `authorize`), `sim/platform/mbedtls/md.h`, and register the plugin in `Controller.cpp`
- [ ] 3.3 Check the token in `WebUIPlugin::handleProfileImageBody` and in the Grind-by-Sync body handler in `MahlkonigPlugin.cpp`
- [ ] 3.4 Add `src/display/ui/default/PairingOverlay.{h,cpp}` and attach it to the info screen's QR code in `DefaultUI.cpp`
- [ ] 3.5 Add the `id` and `auth` TXT records in `mDNSPlugin.cpp`

## 4. Simulator evidence

- [ ] 4.1 Add `sim/SimConsole.{h,cpp}` and the `--console` flag; describe it in `sim/README.md`
- [ ] 4.2 Add `scripts/client_auth_simtest.py` and run it: unsigned clients unchanged with the switch off, pair, signed request, replay, bad MAC, revoked client, switch on (unsigned HTTP and WebSocket upgrade refused without taking a slot), access-point mode
- [ ] 4.3 Take screenshots of the pairing screen, the client list and the switch through the real tap path, and check the tap handler is attached once after revisiting the info screen

## 5. Fork bookkeeping

- [ ] 5.1 List the new paths and edited upstream files in FORK.md
- [ ] 5.2 Build `display`, `display-headless` and `display-sim`; run every native suite
