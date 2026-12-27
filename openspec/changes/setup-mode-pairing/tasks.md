## 1. The rule

- [x] 1.1 Remove `Verdict::Exempt` and `Mode` from `src/display/core/ClientAuth.h` (`check` and `socketMayStay` take `required`), and the access-point flag and its event listener from `ClientAuthPlugin`. In `test/test_client_auth`, cover what setup mode now gets: switch on, unsigned request and socket refused and a signed one accepted, with and without clients; switch off, unsigned handled and counted

## 2. Simulator

- [x] 2.1 Change the access-point case in `scripts/client_auth_simtest.py` to expect the same answers as on Wi-Fi (401 unsigned, refused WebSocket upgrade, signed request accepted, pairing on the access point), and run it and `scripts/web_pairing_simtest.py`
