# Telemetry the uncommanded-heat detector is tested against

The machine's own data, so `test_uncommanded_heat` replays what the boiler really did. Each file says in its first
lines what it shows. Temperatures named `raw` are the controller's own samples; the displayed value is 8 °C lower
(the temperature offset of this machine).

| File | What | Expected |
|---|---|---|
| `flight-record-10.csv` | The event of 2027-01-01: the front-panel steam switch fed the heater around the relay. Four reports a second as the display recorded them (flight record format v1), 120 s before the controller's 170 °C trip to 180 s after. The command is at 0 from 27 s before the trip; the switch went off 70 s after it. | alarm |
| `fault-1-hz.csv` | The same event as the bridge stored it, one sample a second. | alarm |
| `brew-warm-up.csv` | Standby, then a warm-up to brew temperature. | no alarm |
| `steam-heat-up.csv` | A shot, then steam from the touch screen with the switch off: heat-up to 143 °C raw, held, the wand used. | no alarm |
| `cut-after-12-s.csv` | 12 s at full power from a restart, then standby. The reading climbs 15 °C in the 20 s after the cut: what coasting looks like. | no alarm |
| `steam-24-s-then-brew.csv` | 24 s of steam, then brew mode. The reading climbs 20 °C in 25 s after the cut. The owner was testing the steam switch at about this time, so it is not known to be clean. | no alarm |
| `thermocouple-handling.csv` | Standby while the thermocouple wiring was handled: jumps of 10 to 15 °C and back, no fault flag. | no alarm |
| `three-shots.csv` | Brew temperature held, three shots. | no alarm |
| `brew-held-20-min.csv` | Brew temperature held for 20 minutes. | no alarm |

The 1 Hz files are cut from the bridge's Prometheus history (metrics `gaggimate_mode`,
`gaggimate_boiler_temperature_celsius`, `gaggimate_boiler_raw_temperature_celsius`, `gaggimate_heater_on_ratio`,
`gaggimate_boiler_faults`, `gaggimate_boiler_trip_reason`). A second with no sample is a second the display sent no
frame; the rows keep their real spacing (`t_s`).

`heater_on` is what the controller commanded at the heater's pin. Neither board measures the heater's current, which
is why `flight-record-10.csv` shows 0 while the boiler climbs.
