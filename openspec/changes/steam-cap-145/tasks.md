## 1. Steam cap

- [x] 1.1 `STEAM_TARGET_CAP` is 145 and its comment says so; `test/test_temperature_limits/` expects 145, and 153 with an offset of 8
- [x] 1.2 `scripts/flight_recorder_simtest.py`: `STEAM_CAP` is 145

## 2. Checks and bookkeeping

- [x] 2.1 `FORK.md`: the cap's value
- [x] 2.2 `pio test -e native`, `pio run -e display`, `scripts/flight_recorder_simtest.py`; `openspec validate steam-cap-145 --strict`
