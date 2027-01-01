# menu-open Specification

## Purpose

Defines what opening the touch screen's menu does besides showing it. Upstream always ends the running process and puts the machine in brew mode first, so a look at the menu from the steam page ends steam mode. The fork does that only while something runs, or from the status or standby screen; from an idle page the mode stays. The rule is `menuOpenResets` in `src/display/core/ModeMenu.h`.

## Requirements

### Requirement: Opening the menu from an idle screen changes nothing else
When no process is active, opening the menu from the brew, steam, water or grind page, or from the info or profile screen, SHALL only show the menu: the machine SHALL stay in the mode it was in. The rule is `menuOpenResets` in `src/display/core/ModeMenu.h`.

#### Scenario: Steam page
- **WHEN** the machine is in steam mode with nothing running and the owner swipes up on the steam page
- **THEN** the menu is shown and the machine is still in steam mode

#### Scenario: Back to the same mode
- **WHEN** the menu was opened from the steam page and the owner taps Steam
- **THEN** the steam page is shown, the machine is in steam mode, and no pump has run

#### Scenario: Another mode
- **WHEN** the menu was opened from the steam page and the owner taps Brew
- **THEN** the brew page is shown and the machine is in brew mode

### Requirement: Opening the menu still stops what runs
When a process is active, opening the menu SHALL end it and put the machine in brew mode, as upstream. From the status screen and from the standby screen, opening the menu SHALL do what it does upstream whether or not a process is active.

#### Scenario: Water running
- **WHEN** water is being dispensed on the water page and the owner swipes up
- **THEN** the water stops, the machine is in brew mode and the menu is shown

#### Scenario: Shot screen
- **WHEN** the status screen is shown and the owner swipes up
- **THEN** what upstream does happens: any process ends, the machine is in brew mode and the menu is shown
