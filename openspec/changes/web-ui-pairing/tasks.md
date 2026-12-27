## 1. Refactoring (behaviour unchanged)

- [x] 1.1 Move the body of `WebUIPlugin::isOriginAllowed` to `src/display/core/RequestOrigin.h`; `WebUIPlugin` calls it; the simulator test's Origin checks still pass

## 2. The scheme in JavaScript

- [x] 2.1 `web/src/services/sha256.js`: SHA-256 and HMAC-SHA256 over bytes; `web/test/sha256.test.js` against known digests and Node's `crypto`
- [x] 2.2 `web/src/services/auth.js`: base32, pairing strings, proof, key, token, signed path, path class, counter, derived name, name check; `web/test/auth.test.js` reads `test/client_auth_vectors.json`

## 3. The browser

- [x] 3.1 `web/src/services/deviceAuth.js`: the stored record, the `fetch` wrapper with one retry, the socket, pairing, forgetting, the fragment, the state signal; `web/test/device-auth.test.js` with fakes (no key: same requests as before; signed and public paths; other origins; retry; refused; another display's id; fragment removed before any request)
- [x] 3.2 `web/src/components/PairingPrompt.jsx` and `PairingCard.jsx`
- [x] 3.3 Call sites: `index.jsx`, `ApiService.js`, `SystemTab.jsx`; the existing reconnect test still passes

## 4. Grind-by-Sync origin check

- [x] 4.1 The body handler in `MahlkonigPlugin.cpp` also asks `requestOriginAllowed`; `scripts/client_auth_simtest.py` covers a cross-site post and a post with no `Origin`

## 5. Evidence

- [x] 5.1 `scripts/web_pairing_simtest.py`: a real browser against the simulator (pair from the fragment, pair by typing, dashboard with pairing required, unsigned count stays at zero, WebSocket stays up, settings save, profile image, shot files, core dump, restart, revoked browser, unpaired browser with the switch off); screenshots
- [x] 5.2 FORK.md lists the new paths and edited upstream files; lint, web tests, native suites and the three builds pass
