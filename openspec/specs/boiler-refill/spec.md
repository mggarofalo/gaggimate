# boiler-refill Specification

## Purpose

Defines what the fork adds to the boiler refill after steaming on a single-boiler machine. Upstream's Boiler Refill plugin runs the pump for a set time when steam mode is left for anything but standby; nothing on the touch screen names the run, standby skips it or cuts it off, and on the touch screen's menu the entry tapped after leaving steam ends it. In the fork the run is marked as a refill, the brew, water and grind pages say so and say to keep the steam valve closed, standby that someone asks for waits for it (and leaves steam mode through it), and choosing a mode on the touch screen does not end it. Standby the firmware itself orders stays immediate. A refill runs for at most 30 s, and a grind cannot be started while one runs. The rule is in `src/display/core/StandbyAfterRefill.h`; `Controller::requestStandby` applies it and the notice is the `refillNotice` widget of the design project (spec `design-project-edits`).

## Requirements

### Requirement: The brew, water and grind pages name a refill
While a pump run started by the Boiler Refill plugin is active, the touch screen's brew, water and grind pages SHALL show "Refilling boiler" and "Keep the steam valve closed" over the middle of the page, in place of what is there (the profile; the water temperature and its two buttons; the grind target). The notice SHALL go when the run ends. A pump run started in water mode is not a refill and SHALL NOT show it.

#### Scenario: Steam to brew
- **WHEN** the plugin is on, the machine leaves steam mode for brew mode and the pump runs for the configured time
- **THEN** the brew page shows both lines for that time, and then the brew page as before

#### Scenario: Steam to water
- **WHEN** the plugin is on and the owner chooses water straight from steam mode
- **THEN** the water page shows both lines while the refill runs

#### Scenario: Steam to grind
- **WHEN** the plugin is on and the owner chooses grind straight from steam mode
- **THEN** the grind page shows both lines while the refill runs, which is why its start button does nothing

#### Scenario: Hot water
- **WHEN** the owner starts hot water on the water page
- **THEN** no notice shows

#### Scenario: Start during a refill on the brew page
- **WHEN** the owner taps the start button while the notice shows
- **THEN** no brew starts and the refill runs on, as upstream for any running process

### Requirement: The water button stops a refill and does not start water with the same tap
On the water page the bottom button shows stop while a refill runs, as it does for any pump run. A tap on it SHALL stop the refill and SHALL NOT start hot water. Hot water SHALL start only with a tap made when no pump runs.

#### Scenario: First tap
- **WHEN** a refill runs on the water page and the owner taps the button
- **THEN** the pump stops, the notice goes, and no water is drawn

#### Scenario: Second tap
- **WHEN** the owner taps the button again
- **THEN** hot water starts, with no notice

#### Scenario: Plugin off
- **WHEN** the plugin is off
- **THEN** no pump run follows steam mode and nothing is shown

### Requirement: Standby asked for in steam mode refills first
When standby is asked for while the machine is in steam mode, on a single-boiler machine with the plugin on and a refill time above 0, the display SHALL leave steam mode for brew mode, let the refill run, and go to standby when the refill has ended. While standby waits, the brew screen SHALL add "Standby follows" to the notice. The rule is in `src/display/core/StandbyAfterRefill.h`.

#### Scenario: Power button in steam mode
- **WHEN** the owner asks for standby in steam mode
- **THEN** the pump runs for the refill time with the heater aiming at brew temperature, the brew screen shows the notice with "Standby follows", and then the machine is in standby

#### Scenario: Standby timeout in steam mode
- **WHEN** the standby timeout runs out in steam mode
- **THEN** the same happens

#### Scenario: Plugin off or dual boiler
- **WHEN** the plugin is off, its time is 0, or the machine has a dual boiler
- **THEN** standby is immediate, as upstream

### Requirement: Every standby that someone asks for goes through the refill
The refill before standby SHALL apply to the touch screen's power button, the standby timeout, the web UI's mode switch, HomeKit and the auto-wakeup schedule's switch-off.

#### Scenario: Web UI
- **WHEN** the web UI asks for standby while the machine is in steam mode
- **THEN** the refill runs and standby follows, as from the touch screen

### Requirement: Standby asked for during a refill waits for it
When standby is asked for while a refill is active, the display SHALL let the refill end and then go to standby. Any request for a mode during the wait SHALL cancel the standby, including a request for the mode the machine is already in (brew, while it waits). Opening the touch screen's menu is not a request for a mode: while a refill runs it SHALL only show the menu, and SHALL neither stop the refill nor cancel the standby. A refill stopped by hand during the wait SHALL be followed by standby.

#### Scenario: Power button during the refill
- **WHEN** a refill started 1 s ago and the owner asks for standby
- **THEN** the pump runs on to the end of the refill time and the machine then goes to standby

#### Scenario: Changed mind
- **WHEN** standby waits for a refill and the owner enters steam mode again
- **THEN** the machine stays in steam mode when the refill would have ended

#### Scenario: Menu opened during the wait
- **WHEN** standby waits for a refill and the owner opens the menu and taps nothing
- **THEN** the refill runs on and the machine goes to standby when it ends

#### Scenario: Brew asked for during the wait
- **WHEN** standby waits for a refill and the web UI asks for brew mode, which stops the refill
- **THEN** the machine stays in brew mode

#### Scenario: Stop, then standby
- **WHEN** standby waits for a refill and the refill is stopped (a hardware button, the web UI's stop)
- **THEN** the machine goes to standby at once

### Requirement: Standby the firmware orders is immediate
Standby ordered by a controller error, a lost controller link, a firmware update, the start of an autotune, the setup wizard or the start-up mode SHALL take effect at once, without waiting for a refill, as upstream. All of them but the lost link also end the refill; a lost link only sets the mode, as upstream does for every process, and the refill's run ends when its time is up.

#### Scenario: Error during a refill
- **WHEN** the controller reports an error while a refill runs
- **THEN** the pump stops and the machine is in standby at once

### Requirement: Choosing a mode on the touch screen does not lose the refill
The touch screen's menu, brew, water and grind entries SHALL NOT stop a refill that runs, and the water and grind entries SHALL stop the running process of the mode being left before they change the mode, so that the refill the plugin starts on leaving steam mode is neither refused nor stopped. Entering steam mode again SHALL end the refill.

#### Scenario: Refill, menu, brew
- **WHEN** a refill runs on the brew page and the owner opens the menu and taps brew
- **THEN** the refill runs to the end of its time

#### Scenario: Steam to water
- **WHEN** the plugin is on and the owner goes from steam mode to water mode on the touch screen
- **THEN** the pump runs for the refill time in water mode

### Requirement: A refill runs for at most 30 s
The display SHALL run a refill for the configured time, held to between 0 and 30 s. A negative time SHALL run no refill. The limit is in `src/display/core/RefillTime.h`.

#### Scenario: Time typed too long
- **WHEN** the "On steam deactivate" time is set to 60 s and the machine leaves steam mode
- **THEN** the pump runs for 30 s

#### Scenario: Negative time
- **WHEN** the time is set to a negative number
- **THEN** no pump run follows steam mode

### Requirement: A grind cannot be started during a refill
While a refill runs, a request to start a grind SHALL do nothing: no grind starts and no grind start is announced to plugins. The start SHALL work once the refill has ended.

#### Scenario: Grind start during the refill
- **WHEN** the owner goes from steam to grind mode and taps start while the refill runs
- **THEN** nothing grinds and a Smart Grind plug is not switched on

#### Scenario: Grind start after the refill
- **WHEN** the refill has ended and the owner taps start
- **THEN** the grind runs
