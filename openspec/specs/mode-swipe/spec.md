# mode-swipe Specification

## Purpose

Defines what a left or right swipe does on the touch screen's brew, steam, water and grind screens. Upstream changes mode only through the menu (swipe up, then tap an icon) and ignores left and right there. The fork treats those screens as pages side by side (grind, water, brew, steam), lets a swipe move to the neighbouring page among the modes the menu offers, stopping at the ends, through the same functions as the menu's icons, and ignores it while something runs. The order is in `src/display/core/ModeMenu.h`; `src/display/ui/default/ModeSwipe.cpp` applies it.

## Requirements

### Requirement: A left or right swipe on a mode screen changes mode
The brew, steam, water and grind screens SHALL behave as pages side by side, from left to right: grind, water, brew, steam. On any of them a swipe left SHALL show the page to the right and a swipe right the page to the left. A swipe towards a side with no further page SHALL do nothing. The change SHALL be made by the same function as a tap on that mode's icon in the menu. The order is in `src/display/core/ModeMenu.h`.

#### Scenario: Swipe left from brew
- **WHEN** the brew screen is shown, nothing is running, and the owner swipes left
- **THEN** the steam screen is shown and the machine is in steam mode, as after a tap on Steam in the menu

#### Scenario: Swipe right from brew
- **WHEN** the brew screen is shown and the owner swipes right
- **THEN** the water screen is shown and the machine is in water mode

#### Scenario: Swipe right from steam
- **WHEN** the steam screen is shown and the owner swipes right
- **THEN** the brew screen is shown and the machine is in brew mode

#### Scenario: Wrapping
- **WHEN** the steam screen, the right-hand end, is shown and the owner swipes left
- **THEN** the steam screen stays and the machine stays in steam mode; the pages do not wrap round

#### Scenario: The left-hand end without a grinder
- **WHEN** Grind is not offered, the water screen is shown, and the owner swipes right
- **THEN** the water screen stays and the machine stays in water mode

### Requirement: The swipe offers the modes the menu offers
The pages a swipe moves between SHALL be the ones the menu shows an icon for: Grind only when the menu shows it, and Water not on a dual-boiler machine. On a screen whose mode is not among them, a swipe in either direction SHALL show the brew screen.

#### Scenario: No grinder configured
- **WHEN** "Alt Relay / SSR2 Function" is None, Smart Grind is off, and the owner swipes right from the water screen
- **THEN** the water screen stays; no swipe shows the grind screen

#### Scenario: Grinder configured
- **WHEN** the menu shows Grind and the owner swipes right from the water screen
- **THEN** the grind screen is shown; another swipe right does nothing, and a swipe left shows the water screen again

#### Scenario: Grind turned off while its screen is up
- **WHEN** the grind screen is shown, Grind is then turned off in the web UI, and the owner swipes left or right
- **THEN** the brew screen is shown

#### Scenario: Dual boiler
- **WHEN** the machine has two boilers and the owner swipes left from the brew screen
- **THEN** the steam screen is shown as after a tap on Steam in the menu; a swipe right from there shows the brew screen, and a swipe right from brew does nothing unless Grind is offered

### Requirement: A swipe does not interrupt
A left or right swipe SHALL do nothing while a brew, steam, water or grind process is active, and while the brew screen shows the confirmation of a warning or the flush caution. It SHALL NOT change mode on the standby, status, menu and info screens. A swipe up SHALL open the menu as before, and left and right on the profile screen SHALL change profile as before.

#### Scenario: Water running
- **WHEN** the water screen is shown, water is being dispensed, and the owner swipes left
- **THEN** the water keeps running and the water screen stays

#### Scenario: Standby
- **WHEN** the standby screen is shown and the owner swipes left
- **THEN** the standby screen stays and the machine stays in standby: a swipe is not a tap (`touch-guards`)

#### Scenario: Swipe up
- **WHEN** the steam screen is shown and the owner swipes up
- **THEN** the menu is shown

#### Scenario: Flush caution
- **WHEN** the flush caution is shown on the brew page and the owner swipes left
- **THEN** the caution stays and the machine stays in brew mode
