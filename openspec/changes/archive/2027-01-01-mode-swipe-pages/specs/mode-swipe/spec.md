## MODIFIED Requirements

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
