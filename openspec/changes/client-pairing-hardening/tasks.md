## 1. Refactoring (behaviour unchanged)

- [ ] 1.1 Simulator shim: pass the upgrade request with the WebSocket connect event and add `AsyncWebSocket::close(id, code, reason)`, as the library has them; add `g_simNvsFail` to the `Preferences` shim and `nvs fail on|off` to the console

## 2. Rules

- [ ] 2.1 `ClientAuth.h`: one reason and the same work for an empty slot and a wrong MAC; report the slot a token was signed with; `wipe` and `Wiped`; which sockets may stay (`socketMayStay`); tests
- [ ] 2.2 `PairingCode.h`: `redeem` computes the proof whether or not a window is open; tests
- [ ] 2.3 A vector and a path note for `+`; regenerate `test/client_auth_vectors.json`

## 3. Firmware

- [ ] 3.1 `ClientAuthPlugin`: list admitted sockets, close them on the switch and on a revoke, gate messages; three calls in `WebSocketHandler.cpp` and `closeClient` in its header
- [ ] 3.2 Store, then apply, for pair, revoke and the switch; `PairingControl` reports failure and the panel shows it
- [ ] 3.3 Wipe working copies of the key and the code; the panel remembers a serial, not the URL
- [ ] 3.4 Draw the per-boot value when the web server starts

## 4. Evidence

- [ ] 4.1 `scripts/client_auth_simtest.py`: sockets on switch and revoke (closed, later command ignored, signed socket unaffected), storage failures, `bad-mac` for an empty slot, `+` in a path; native suites pass
- [ ] 4.2 FORK.md lists `WebSocketHandler` and the `Preferences` shim; `display`, `display-headless` and `display-sim` build
