## 1. Access point address

- [x] 1.1 `requestOriginAllowed` lists the access point's address only while the Wi-Fi mode includes the access point; `test/test_origin_policy/` covers the list without it

## 2. Checks and bookkeeping

- [x] 2.1 FORK.md says so in the web request policy entry
- [x] 2.2 `pio test -e native`, `pio run -e display -e display-sim`; `openspec validate origin-ap-address --strict`
