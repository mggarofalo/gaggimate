## MODIFIED Requirements

### Requirement: Standby is one tap away on every mode page
The brew, steam, water and grind pages SHALL each show a standby button at the same place on the right. A tap on it SHALL do what the menu's power icon does. It SHALL stay live while a process is active on the page. The place is in `home_controls` in `scripts/eez/fork_edits.py` (spec `design-project-edits`).

#### Scenario: Standby from steam
- **WHEN** the steam page is shown, the machine does not refill the boiler after steam, and the owner taps the standby button
- **THEN** the machine is in standby and the standby screen is shown

#### Scenario: Standby from steam with the Boiler Refill plugin on
- **WHEN** the steam page is shown on a machine that refills the boiler after steam and the owner taps the standby button
- **THEN** the brew page is shown with the refill notice and "Standby follows", and when the refill has ended the machine is in standby and the standby screen is shown, as `boiler-refill` specifies

#### Scenario: Same place on each page
- **WHEN** the owner swipes from water to brew to steam
- **THEN** the standby button is at the same place on all three

#### Scenario: While water runs
- **WHEN** water is being dispensed on the water page and the owner taps the standby button
- **THEN** the water stops and the machine is in standby
